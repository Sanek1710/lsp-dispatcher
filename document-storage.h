

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "protocol.h"

struct Document {
  int64_t storage_version;
  int version;
  // 4 bytes padding
  std::string content;
};

class DocumentStorage {
 public:
  DocumentStorage() = default;
  DocumentStorage(const DocumentStorage&) = delete;

  void on_did_open(const DidOpenTextDocumentParams& opened_doc);
  void on_did_change(const DidChangeTextDocumentParams& changed_doc);
  void on_did_close(const DidCloseTextDocumentParams& closed_doc);

  std::shared_ptr<const Document> get_by_uri(const std::string& uri) const;
  auto get_all_changed_since(int64_t last_global_version) const;

  size_t documents_open() const { return documents.size(); }
  int64_t global_version() const { return version; }

 private:
  std::atomic_int64_t version = 0;
  std::unordered_map<std::string, std::shared_ptr<Document>> documents;
  mutable std::mutex mutex;

  std::unique_ptr<Document> make_document(int version, std::string content);
};
