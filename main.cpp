#include <functional>
#include <iostream>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

#include "document-storage.h"
#include "error.h"
#include "json-rpc/lsp-transport.h"
#include "jsonrpc-dispatcher.h"

struct UserParams {
  std::string name;
};
struct User {
  std::string name;
  int age;
  int height;
  double weight;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(UserParams, name);
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(User, name, age, height, weight);

template <typename Result>
using Callback = std::function<bool(Result)>;

struct Handulero {
  Error get_user(const UserParams& params, Callback<User> reply) {
    reply(User{.name = params.name, .age = 1, .height = 2, .weight = INFINITY});
    return StringError{"fuu"};
  }
  Error on_user(const UserParams& params) {
    std::cerr << "user met\n";
    return StringError{"fuu"};
  }
};

int test_jsonrpc() {
  std::istringstream istr{
      "Content-Length: 189\r\n\r\n"
      R"json({
        "jsonrpc": "2.0",
        "error": {
          "code":-32602,
          "data":{"detail":"missing field"},
          "message":"Invalid params"
        },
        "id":123
      })json"

      "Content-Length: 118\r\n\r\n"
      R"json({
        "jsonrpc": "2.0",
        "id":1,
        "method": "test/method",
        "params": {"name":"Dave"}
      })json"

      "Content-Length: 102\r\n\r\n"
      R"json({
        "jsonrpc": "2.0",
        "method": "test/method",
        "params": {"name":"Dave"}
      })json"};

  auto transport =
      std::make_unique<LspStdioTransport>(istr, std::cout, /*newline*/ true);
  Dispatcher dispatcher{std::move(transport)};

  Handulero handulerer;
  dispatcher.bind_call("test/method", &handulerer, &Handulero::get_user);
  dispatcher.bind_notification("test/method", &handulerer, &Handulero::on_user);

  auto err = dispatcher.loop();
  if (err) {
    std::cerr << err.message() << "\n";
    return err.value();
  }
  return 0;
}

int test_docstore() {
  DocumentStorage doc_storage;
  auto l = std::string(LanguageID::cpp);
  doc_storage.on_did_open({.textDocument = {
                               .uri = "file",
                               .languageId = {LanguageID::cpp},
                               .version = 1,
                               .text = "hello world",
                           }});

  doc_storage.on_did_change(
      {.textDocument{"file", 2},
       .contentChanges = {
           TextDocumentContentChangeEvent{.text = "world"},
       }});
  doc_storage.on_did_change(
      {.textDocument{"file", 3},
       .contentChanges = {
           TextDocumentContentChangeEvent{.range =
                                              Range{
                                                  .start = {0, 2},
                                                  .end = {0, 4},
                                              },
                                          .text = "world"},
       }});
  return 0;
}

int main() {
  // test_jsonrpc();
  test_docstore();
  return 0;
}
