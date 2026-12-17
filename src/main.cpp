#include <getopt.h>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/world.hpp"

struct Options {
  std::string input_file;
  std::string output_file = "output.json";
  GridAlgorithm algorithm = GridAlgorithm::AStar;
};

void print_usage(const char* program) {
  std::cout
      << "Usage: " << program
      << " --json <file> [--output <file>] [--algorithm <name>]\n\n"
      << "  -j, --json <file>       Input JSON map file\n"
      << "  -o, --output <file>     Output JSON file (default: output.json)\n"
      << "  -a, --algorithm <name>  astar, dijkstra, bfs, or dfs (default: "
         "astar)\n"
      << "  -h, --help              Show this help\n";
}

Options parse_args(int argc, char* argv[]) {
  static const option long_options[] = {
      {"json", required_argument, nullptr, 'j'},
      {"output", required_argument, nullptr, 'o'},
      {"algorithm", required_argument, nullptr, 'a'},
      {"help", no_argument, nullptr, 'h'},
      {nullptr, 0, nullptr, 0},
  };

  std::string input_file;
  std::string output_file = "output.json";
  GridAlgorithm algorithm = GridAlgorithm::AStar;

  int opt;
  while ((opt = getopt_long(argc, argv, "j:o:a:h", long_options, nullptr)) !=
         -1) {
    switch (opt) {
      case 'j':
        input_file = optarg;
        break;
      case 'o':
        output_file = optarg;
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

  return {input_file, output_file, algorithm};
}

int main(int argc, char* argv[]) {
  Options opts = parse_args(argc, argv);
  if (opts.input_file.empty()) {
    std::cerr << "missing required --json <file>\n";
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  std::stringstream error;
  World* world =
      WorldFactory::createWorld(opts.input_file, opts.algorithm, error);
  if (world == nullptr) {
    std::cerr << "failed to load '" << opts.input_file << "': " << error.str()
              << '\n';
    return EXIT_FAILURE;
  }

  TerrainGrid* terrain = world->terrain();
  const auto& starts = terrain->starts();
  const auto& targets = terrain->targets();
  std::cout << "loaded " << terrain->name << " (" << terrain->tile_width << "x"
            << terrain->tile_height << ") starts=" << starts.size()
            << " targets=" << targets.size() << " units=" << world->units.size()
            << " algorithm=" << grid_algorithm_name(world->algorithm());
  if (targets.size() == 1) {
    std::cout << " target=(" << targets.front().first << ','
              << targets.front().second << ')';
  }
  std::cout << '\n';

  std::vector<int> finished_unit_ids;
  while (finished_unit_ids.size() < world->units.size()) {
    world->poll(finished_unit_ids);
  }
  std::sort(finished_unit_ids.begin(), finished_unit_ids.end());

  nlohmann::json output;
  output["units"] = nlohmann::json::array();

  for (const int id : finished_unit_ids) {
    const auto found = world->units.find(id);
    if (found == world->units.end()) {
      continue;
    }

    const AbstractUnit& unit = *found->second;
    const bool failed = unit.state() == AbstractUnit::State::Failed;

    std::cout << "unit " << id << ':';
    nlohmann::json entry;
    entry["id"] = id;
    entry["state"] = failed ? "failed" : "finished";
    entry["path"] = nlohmann::json::array();

    if (failed) {
      std::cout << " not reached\n";
    } else {
      for (const auto& [x, y] : unit.history()) {
        std::cout << " (" << x << ',' << y << ')';
        entry["path"].push_back({x, y});
      }
      std::cout << '\n';
    }
    output["units"].push_back(entry);
  }

  std::ofstream output_file(opts.output_file);
  if (!output_file) {
    std::cerr << "cannot write '" << opts.output_file << "'\n";
    delete world;
    return EXIT_FAILURE;
  }
  output_file << output.dump(2) << '\n';
  if (!output_file) {
    std::cerr << "failed to write '" << opts.output_file << "'\n";
    delete world;
    return EXIT_FAILURE;
  }

  delete world;
  return EXIT_SUCCESS;
}
