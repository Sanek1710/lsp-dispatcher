#include "jsonrpc-dispatcher.h"

bool Dispatcher::on_call(json id, std::string method,
                         std::optional<json> params) {
  auto handler_it = call_handlers.find(method);
  if (handler_it == call_handlers.end()) {
    json_transport.error(std::move(id),
                         JsonRpcRuntimeError{JsonRpcErrc::MethodNotFound,
                                             "no method: " + method});
    return true;
  }
  Error err = handler_it->second(std::move(params), [this, id](json result) {
    json_transport.reply(id, std::move(result));
    return true;
  });
  if (!err) return true;
  if (err.is<JsonRpcError>()) {
    json_transport.error(std::move(id), *err.target<JsonRpcError>());
    return true;
  }
  json_transport.error(
      std::move(id),
      JsonRpcRuntimeError{JsonRpcErrc::InternalError, err.message()});
  return true;
}

bool Dispatcher::on_notify(std::string method, std::optional<json> params) {
  auto handler_it = notification_handlers.find(method);
  if (handler_it == notification_handlers.end()) {
    json_transport.error(
        nullptr, JsonRpcRuntimeError{JsonRpcErrc::MethodNotFound,
                                     "no notification method: " + method});
    return true;
  }
  Error err = handler_it->second(std::move(params));
  if (!err) return true;
  if (err.is<JsonRpcError>()) {
    json_transport.error(nullptr, *err.target<JsonRpcError>());
    return true;
  }
  json_transport.error(
      nullptr, JsonRpcRuntimeError{JsonRpcErrc::InvalidParams, err.message()});
  return true;
}

bool Dispatcher::on_reply(json id, json result) {
  auto handler_node = result_handlers.extract(id);
  if (!handler_node.empty()) {
    handler_node.mapped()(std::move(result));
  }
  error_handlers.erase(id);
  return true;
}

bool Dispatcher::on_error(json id, int code, std::string message,
                          std::optional<json> data) {
  auto handler_node = error_handlers.extract(id);
  if (!handler_node.empty()) {
    handler_node.mapped()(
        std::move(JsonRpcRuntimeError{code, std::move(message)}));
  }
  result_handlers.erase(id);
  return true;
}
