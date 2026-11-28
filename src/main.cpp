#include <iostream>
#include <print>

#include "exception.h"
#include "window.h"

auto main() -> int {
  std::println("Hello World");

  try {
    game::Window window{800u, 600u};

    while (window.running()) {
    }
  } catch (const game::Exception &err) {
    std::println(std::cerr, "{}", err);
  } catch (...) {
    std::println(std::cerr, "unknown exception");
  }

  return 0;
}
