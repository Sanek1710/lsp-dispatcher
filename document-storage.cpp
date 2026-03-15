#include "document-storage.h"

#include <iostream>

namespace {

size_t find_line_start(std::string_view content, uint32_t from_line,
                       uint32_t target_line, size_t offset) {
  for (uint32_t i = from_line; i < target_line && offset != std::string::npos;
       ++i) {
    offset = content.find('\n', offset);
    if (offset != std::string::npos) offset++;
  }
  return (offset == std::string::npos) ? content.size() : offset;
}

void apply_change(std::string& content,
                  const TextDocumentContentChangeEvent& change) {
  if (!change.range) {
    content = change.text;
    return;
  }
  const auto& range = *change.range;

  size_t start_line_pos = find_line_start(content, 0, range.start.line, 0);
  size_t start_offset =
      std::min(start_line_pos + range.start.character, content.size());

  size_t end_line_pos = find_line_start(content, range.start.line,
                                        range.end.line, start_line_pos);
  size_t end_offset =
      std::min(end_line_pos + range.end.character, content.size());

  if (start_offset > end_offset) end_offset = start_offset;
  content.replace(start_offset, end_offset - start_offset, change.text);
}

}  // namespace

void DocumentStorage::on_did_open(const DidOpenTextDocumentParams& opened_doc) {
  const std::lock_guard lock{mutex};
  documents.insert_or_assign(opened_doc.textDocument.uri,
                             make_document(opened_doc.textDocument.version,
                                           opened_doc.textDocument.text));
  std::cerr << "  -> " << opened_doc.textDocument.version << ": "
            << opened_doc.textDocument.text << "\n";
}

void DocumentStorage::on_did_change(
    const DidChangeTextDocumentParams& changed_doc) {
  const std::lock_guard lock{mutex};

  auto doc_it = documents.find(changed_doc.textDocument.uri);
  if (doc_it == documents.end() || !doc_it->second) return;
  auto& stored_doc = doc_it->second;

  const int old_version = stored_doc->version;
  if (old_version >= changed_doc.textDocument.version) return;
  stored_doc = make_document(
      changed_doc.textDocument.version,
      // we can steal content if document only used by storage
      (stored_doc.use_count() > 1) ? stored_doc->content
                                   : std::move(stored_doc->content));

  if (changed_doc.contentChanges.empty()) return;

  for (auto& change : changed_doc.contentChanges) {
    apply_change(stored_doc->content, change);
  }

  std::cerr << old_version << " -> " << stored_doc->version << ": "
            << stored_doc->content << "\n";
}

void DocumentStorage::on_did_close(
    const DidCloseTextDocumentParams& closed_doc) {
  const std::lock_guard lock{mutex};
  documents.erase(closed_doc.textDocument.uri);
}

std::shared_ptr<const Document> DocumentStorage::get_by_uri(
    const std::string& uri) const {
  const std::lock_guard lock{mutex};
  auto doc_it = documents.find(uri);
  if (doc_it == documents.end()) return nullptr;
  return doc_it->second;
}

auto DocumentStorage::get_all_changed_since(int64_t last_global_version) const {
  std::vector<std::pair<std::string, std::shared_ptr<const Document>>> snapshot;

  const std::lock_guard lock{mutex};
  for (const auto& [uri, stored_doc] : documents) {
    if (stored_doc->storage_version <= last_global_version) continue;
    snapshot.emplace_back(uri, stored_doc);
  }
  return snapshot;
}

std::unique_ptr<Document> DocumentStorage::make_document(int version,
                                                         std::string content) {
  return std::make_unique<Document>(Document{
      .storage_version = ++this->version,
      .version = version,
      .content = std::move(content),
  });
}
