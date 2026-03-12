

#include <atomic>
#include <functional>

#include "error.h"
#include "json-rpc/json-rpc.h"
#include "json-rpc/transport.h"
#include "nlohmann/json.hpp"

class Dispatcher : private JsonRpcHandler {
 public:
  Dispatcher(std::unique_ptr<Transport> transport)
      : json_transport(std::move(transport)) {}

 private:
  template <typename ResultT>
  using Callback = std::function<bool(ResultT)>;

  template <typename... Args>
  using Handler = std::function<void(Args...)>;
  template <typename... Args>
  using ErroryHandler = std::function<Error(Args...)>;

  template <typename HandlerT>
  using HandlerMap = std::unordered_map<std::string, HandlerT>;

  template <typename HandlerT>
  using IncomingHandlerMap = std::unordered_map<json, HandlerT>;

  bool on_call(json id, std::string method,
               std::optional<json> params) override;

  bool on_notify(std::string method, std::optional<json> params) override;

  bool on_reply(json id, json result) override;

  bool on_error(json id, int code, std::string message,
                std::optional<json> data) override;

 public:
  template <typename Params, typename Result, typename ThisT>
  void bind_call(std::string method, ThisT* that,
                 Error (ThisT::*Handler)(const Params&, Callback<Result>));
  template <typename Params, typename ThisT>
  void bind_notification(std::string method, ThisT* that,
                         Error (ThisT::*handler)(const Params&));

  template <typename Result, typename Params, typename ThisT>
  void request(std::string method, const Params& params, ThisT* that,
               Error (ThisT::*handler)(Result),
               Callback<Error> on_error = nullptr);

  std::error_code loop() { return json_transport.loop(*this); }

 private:
  JsonRpcTransport json_transport;

  std::atomic_size_t send_id = 0;
  size_t next_send_id() { return send_id++; }

  HandlerMap<ErroryHandler<json, Callback<json>>> call_handlers;
  HandlerMap<ErroryHandler<json>> notification_handlers;

  IncomingHandlerMap<Handler<json>> result_handlers;
  IncomingHandlerMap<Handler<JsonRpcError>> error_handlers;

  template <typename T>
  JsonRpcError safe_to_json(json& raw, const T& into);

  template <typename T>
  JsonRpcError safe_from_json(const json& raw, T& into);
};

template <typename T>
JsonRpcError Dispatcher::safe_to_json(json& raw, const T& into) {
  try {
    to_json(raw, into);
  } catch (const json::exception& err) {
    return JsonRpcRuntimeError(JsonRpcErrc::InternalError, err.what());
  } catch (const std::runtime_error& err) {
    return JsonRpcRuntimeError(JsonRpcErrc::InternalError, err.what());
  } catch (...) {
    return JsonRpcError(JsonRpcErrc::InternalError);
  }
  return JsonRpcError(JsonRpcError::Success);
}

template <typename T>
JsonRpcError Dispatcher::safe_from_json(const json& raw, T& into) {
  try {
    from_json(raw, into);
  } catch (const json::exception& err) {
    return JsonRpcRuntimeError(JsonRpcErrc::ParseError, err.what());
  } catch (const std::runtime_error& err) {
    return JsonRpcRuntimeError(JsonRpcErrc::ParseError, err.what());
  } catch (...) {
    return JsonRpcError(JsonRpcErrc::ParseError);
  }
  return JsonRpcError(JsonRpcError::Success);
}

template <typename Result, typename Params, typename ThisT>
void Dispatcher::request(std::string method, const Params& params, ThisT* that,
                         Error (ThisT::*handler)(Result),
                         Callback<Error> on_error) {
  size_t id = next_send_id();
  result_handlers[id] = [that, handler](json raw_result) -> Error {
    Result result;
    JsonRpcError result_error = from_json(raw_result, result);
    if (result_error) return result_error;
    return (that->*handler)(std::move(result));
  };
  if (on_error) {
    error_handlers[id] = [on_error = std::move(on_error)](JsonRpcError err) {
      on_error(std::move(err));
    };
  }
}

template <typename Params, typename Result, typename ThisT>
void Dispatcher::bind_call(std::string method, ThisT* that,
                           Error (ThisT::*handler)(const Params&,
                                                   Callback<Result>)) {
  call_handlers[std::move(method)] = [this, that, handler](
                                         json raw_params,
                                         Callback<json> reply) -> Error {
    Params params;
    if (Error err = safe_from_json(raw_params, params)) return err;
    JsonRpcError result_error{JsonRpcError::Success};
    Error err = (that->*handler)(
        params, [this, &result_error, reply = std::move(reply)](Result result) {
          json raw_result;
          result_error = safe_to_json(raw_result, result);
          if (result_error) return false;
          return reply(raw_result);
        });
    if (err) return err;
    return result_error;
  };
}

template <typename Params, typename ThisT>
void Dispatcher::bind_notification(std::string method, ThisT* that,
                                   Error (ThisT::*handler)(const Params&)) {
  notification_handlers[std::move(method)] = [this, that,
                                              handler](json raw_params) {
    Params params;
    if (Error err = safe_from_json(raw_params, params)) return err;
    return (that->*handler)(params);
  };
}