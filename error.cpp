#include "error.h"

#include <iostream>
#include <string>

struct HttpError {
  int status;
  int code() const { return status; }
  std::string message() const { return "HTTP stuff"; }
  // Сами определяем логику успеха для этого типа
  bool is_success() const { return status >= 200 && status < 300; }
};

struct SimpleError {
  int code() const {
    return 1;
  }  // 1 — это всегда ошибка, так как нет is_success()
  std::string message() const { return "Simple fail"; }
};

struct FastError {
  int code() const { return 500; }
  // Возвращаем строковый литерал (не аллоцирует память)
  std::string_view message() const { return "Critical Failure"; }
};

struct DynamicError {
  std::string msg;
  int code() const { return 404; }
  std::string message() const { return msg; }
};

struct LibError {
  int err_ptr;
  int code() const { return err_ptr; }
  std::string message() const { return "Library Fail"; }
  explicit operator bool() const { return err_ptr != 0; }
};

// 2. Ошибка через явный метод is_error
struct HttpResult {
  int status;
  int code() const { return status; }
  std::string message() const { return "HTTP Context"; }
  bool is_error() const { return status >= 400; }  // 200 - успех, 404 - ошибка
};

int main() {
  Error e1 = LibError{0};      // Успех (operator bool вернул false)
  Error e2 = HttpResult{200};  // Успех (is_error вернул false)
  Error e3 = HttpResult{404};  // Ошибка (is_error вернул true)

  auto check = [](std::string_view name, const Error& e) {
    std::cout << name << ": ok=" << e.ok() << ", is_err=" << (bool)e
              << ", code=" << e.code() << "\n";
  };

  check("Lib Success", e1);
  check("HTTP 200   ", e2);
  check("HTTP 404   ", e3);

  if (auto* p = e3.target<HttpResult>()) {
    std::cout << "Extracted status: " << p->status << "\n";
  }

  Error e11 = HttpError{201};  // Успех (по логике HttpError)
  Error e21 = HttpError{404};  // Ошибка
  Error e31 = SimpleError{};   // Ошибка (код != 0)

  if (e11.ok()) std::cout << "E1 is OK\n";
  if (e21) std::cout << "E2 is Error: " << e21.code() << "\n";
  if (e31) std::cout << "E3 is Error: " << e31.code() << "\n";

  Error err = DynamicError{"File not found"};

  // Нет копирования строки, просто просмотр данных внутри err
  std::cout << err.message() << " (code: " << err.code() << ")\n";

  return 0;
}
