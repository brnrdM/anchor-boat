#include <getopt.h>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

#ifdef ANCHOR_WEB_MAP
#include <emscripten.h>
#endif

#include "core/world.hpp"
#include "ui/app.hpp"

namespace {

struct Options {
  std::string input_file;
  GridAlgorithm algorithm = GridAlgorithm::AStar;
};

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " --json <file> [--algorithm <name>]\n\n"
            << "  -j, --json <file>       Input JSON map file\n"
            << "  -a, --algorithm <name>  astar, dijkstra, bfs, or dfs "
               "(default: astar)\n"
            << "  -h, --help              Show this help\n";
}

Options parse_args(int argc, char* argv[]) {
  static const option long_options[] = {
      {"json", required_argument, nullptr, 'j'},
      {"algorithm", required_argument, nullptr, 'a'},
      {"help", no_argument, nullptr, 'h'},
      {nullptr, 0, nullptr, 0},
  };

  std::string input_file = {};
  GridAlgorithm algorithm = GridAlgorithm::AStar;

  int opt;
  while ((opt = getopt_long(argc, argv, "j:a:h", long_options, nullptr)) !=
         -1) {
    switch (opt) {
      case 'j':
        input_file = optarg;
        break;
      case 'a': {
        const std::optional<GridAlgorithm> parsed =
            parse_grid_algorithm(optarg);
        if (!parsed) {
          std::cerr << "invalid algorithm '" << optarg
                    << "'; expected one of: " << grid_algorithm_tokens()
                    << '\n';
          std::exit(EXIT_FAILURE);
        }
        algorithm = *parsed;
        break;
      }
      case 'h':
        print_usage(argv[0]);
        std::exit(EXIT_SUCCESS);
      default:
        print_usage(argv[0]);
        std::exit(EXIT_FAILURE);
    }
  }

  return {input_file, algorithm};
}

void print_loaded(const World& world) {
  const TerrainGrid* terrain = world.terrain();
  const auto& starts = terrain->starts();
  const auto& targets = terrain->targets();
  std::cout << "loaded " << terrain->name << " (" << terrain->tile_width << "x"
            << terrain->tile_height << ") starts=" << starts.size()
            << " targets=" << targets.size() << " units=" << world.units.size()
            << " algorithm=" << grid_algorithm_name(world.algorithm());
  if (targets.size() == 1) {
    std::cout << " target=(" << targets.front().first << ','
              << targets.front().second << ')';
  }
  std::cout << '\n';
}

}  // namespace

int main(int argc, char* argv[]) {
  const Options opts = parse_args(argc, argv);
  std::string input_file = opts.input_file;
#ifdef ANCHOR_WEB_MAP
  if (input_file.empty()) {
    input_file = ANCHOR_WEB_MAP;
  }
#endif
  if (input_file.empty()) {
    std::cerr << "missing required --json <file>\n";
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  std::stringstream error;
  std::unique_ptr<World> world(
      WorldFactory::createWorld(input_file, opts.algorithm, error));
  if (!world) {
    std::cerr << "failed to load '" << input_file << "': " << error.str()
              << '\n';
#ifdef ANCHOR_WEB_MAP
    EM_ASM(
        {
          if (window.anchorError)
            window.anchorError(UTF8ToString($0));
        },
        error.str().c_str());
#endif
    return EXIT_FAILURE;
  }

  print_loaded(*world);
#ifdef ANCHOR_WEB_MAP
  EM_ASM({
    if (window.anchorStarted)
      window.anchorStarted();
  });
  constexpr anchor::Mode kInitialMode = anchor::Mode::Simulate;
#else
  constexpr anchor::Mode kInitialMode = anchor::Mode::Playback;
#endif
  anchor::AnchorApp app(std::move(world), input_file, kInitialMode);
  return app.run();
}
