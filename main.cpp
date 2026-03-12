#include <functional>
#include <iostream>
#include <memory>
#include <ostream>
#include <sstream>
#include <system_error>
#include <utility>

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

int main() {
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

  User user;
  json j = json{
      {"name", "al"},
  };
  to_json(j, user);

  std::cerr << "hello" << "\n";
  return 0;
}
