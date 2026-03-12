#pragma once

#include <memory>
#include <string>
#include <system_error>
#include <type_traits>

template <typename T, typename = void>
struct has_is_success : std::false_type {};

template <typename T>
struct has_is_success<
    T, std::void_t<decltype(std::declval<const T>().is_success())>>
    : std::true_type {};

template <typename T, typename = void>
struct is_bool_castable : std::false_type {};
template <typename T>
struct is_bool_castable<
    T, std::void_t<decltype(static_cast<bool>(std::declval<const T>()))>>
    : std::true_type {};

class Error {
  using TypeId = void (*)();
  template <typename T>
  static void type_id_fn() {}

  struct Concept {
    virtual ~Concept() = default;
    virtual int code() const = 0;
    virtual std::string message() const = 0;
    virtual bool is_error_state() const = 0;
    virtual TypeId type_id() const = 0;
    virtual void* get_raw() = 0;
    virtual const void* get_raw() const = 0;
  };

  template <typename T>
  struct Model : Concept {
    Model(T value) : data(std::move(value)) {}

    int code() const override {
      auto val = data.code();
      if constexpr (std::is_enum_v<decltype(val)>) {
        return static_cast<int>(
            static_cast<std::underlying_type_t<decltype(val)>>(val));
      } else {
        return static_cast<int>(val);
      }
    }

    std::string message() const override { return data.message(); }

    bool is_error_state() const override {
      if constexpr (has_is_success<T>::value)
        return !data.is_success();
      else if constexpr (is_bool_castable<T>::value) {
        return static_cast<bool>(data);
      } else
        return code() != 0;
    }

    TypeId type_id() const override { return &type_id_fn<T>; }
    void* get_raw() override { return &data; }
    const void* get_raw() const override { return &data; }

    T data;
  };

  std::unique_ptr<Concept> self;

 public:
  Error() = default;

  template <typename T, typename = std::enable_if_t<
                            !std::is_same_v<std::decay_t<T>, Error>>>
  Error(T&& value)
      : self(std::make_unique<Model<std::decay_t<T>>>(std::forward<T>(value))) {
  }
  Error(Error&& other) : self(std::move(other.self)) { other.self = nullptr; };
  Error(const Error& other) = delete;
  Error& operator=(const Error& other) = delete;

  bool ok() const { return !self || !self->is_error_state(); }
  explicit operator bool() const { return !ok(); }

  int code() const { return self ? self->code() : 0; }
  std::string message() const { return self ? self->message() : "OK"; }

  template <typename T>
  bool is() const {
    return self && self->type_id() == &type_id_fn<T>;
  }
  template <typename T>
  T* target() {
    return is<T>() ? static_cast<T*>(self->get_raw()) : nullptr;
  }
  template <typename T>
  const T* target() const {
    return is<T>() ? static_cast<const T*>(self->get_raw()) : nullptr;
  }

  static Error success() { return Error{}; }
};

class StringError {
 public:
  StringError(std::string message) : _message(message) {}
  int code() const { return _code; }
  std::string message() const { return _message; }

 private:
  int _code = -1;
  std::string _message;
};

class SystemError {
  public:
  SystemError(std::error_code ec) : ec(ec) {}
  int code() const { return ec.value(); }
  std::string message() const { return ec.message(); }
private:
  std::error_code ec;
};
