#include "app/application.h"
#include "app/options.h"

int main(int argc, char** argv) {
  const std::optional<Options> options = ParseOptions(argc, argv);
  return options ? RunApplication(*options) : 2;
}
