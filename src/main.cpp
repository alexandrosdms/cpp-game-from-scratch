#include <iostream>
#include <print>

#include "exception.h"
#include "window.h"

auto bar() -> void { throw game::Exception("err"); }

auto foo() -> void { bar(); }

auto main() -> int {
  std::println("Hello World");

  try {
    foo();
  } catch (const game::Exception &err) {
    std::println(std::cerr, "{}", err);
  }
  // game::Window window{800u, 600u};

  // while (window.running()) {
  // }

  return 0;
}
