#include <getopt.h>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

#include "world.hpp"

struct Options {
  std::string input_file;
  std::string output_file = "output.json";
};

void print_usage(const char* program) {
  std::cout
      << "Usage: " << program << " --json <file> [--output <file>]\n\n"
      << "  -j, --json <file>    Input JSON map file\n"
      << "  -o, --output <file>  Output JSON file (default: output.json)\n"
      << "  -h, --help           Show this help\n";
}

Options parse_args(int argc, char* argv[]) {
  static const option long_options[] = {
      {"json", required_argument, nullptr, 'j'},
      {"output", required_argument, nullptr, 'o'},
      {"help", no_argument, nullptr, 'h'},
      {nullptr, 0, nullptr, 0},
  };

  std::string input_file;
  std::string output_file = "output.json";

  int opt;
  while ((opt = getopt_long(argc, argv, "j:o:h", long_options, nullptr)) !=
         -1) {
    switch (opt) {
      case 'j':
        input_file = optarg;
        break;
      case 'o':
        output_file = optarg;
        break;
      case 'h':
        print_usage(argv[0]);
        std::exit(EXIT_SUCCESS);
      default:
        print_usage(argv[0]);
        std::exit(EXIT_FAILURE);
    }
  }

  return {input_file, output_file};
}

int main(int argc, char* argv[]) {
  Options opts = parse_args(argc, argv);
  if (opts.input_file.empty()) {
    std::cerr << "missing required --json <file>\n";
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  std::stringstream error;
  World* world = WorldFactory::createWorld(opts.input_file, error);
  if (world == nullptr) {
    std::cerr << "failed to load '" << opts.input_file << "': " << error.str()
              << '\n';
    return EXIT_FAILURE;
  }

  TerrainGrid* terrain = world->terrain();
  std::cout << "loaded " << terrain->name << " (" << terrain->tile_width << "x"
            << terrain->tile_height << ") start=(" << terrain->start_x() << ","
            << terrain->start_y() << ") target=(" << terrain->target_x() << ","
            << terrain->target_y() << ") units=" << world->units.size() << '\n';

  delete world;
  return EXIT_SUCCESS;
}
