#ifndef ORRERY_GL_TESTS_CHECK_H_
#define ORRERY_GL_TESTS_CHECK_H_

#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

inline void Require(bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

inline void RequireNear(double actual,
                        double expected,
                        double tolerance,
                        const std::string& label) {
  if (!(std::abs(actual - expected) <= tolerance)) {
    std::ostringstream stream;
    stream.precision(12);
    stream << label << ": expected " << expected << " +/- " << tolerance
           << ", got " << actual;
    throw std::runtime_error(stream.str());
  }
}

// Runs one named test and returns 1 if it failed, so main() can sum failures.
inline int RunTest(const char* name, void (*test)()) {
  try {
    test();
    std::cout << "[PASS] " << name << '\n';
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "[FAIL] " << name << ": " << error.what() << '\n';
    return 1;
  }
}

#endif  // ORRERY_GL_TESTS_CHECK_H_
