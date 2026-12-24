#include <bsim/cli/cli.hpp>
#include <bsim/cli/output_panel.hpp>

#include <bsim/core/batch_analyzer.hpp>
#include <bsim/core/binary_image.hpp>
#include <bsim/similarity/batch_similarity.hpp>
#include <bsim/similarity/similarity_engine.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace bsim::cli {

namespace {

#ifndef BSIM_VERSION
#define BSIM_VERSION "development"
#endif

constexpr std::size_t corpus_warning_threshold = 100;
constexpr std::size_t default_top_k = 100;

std::size_t default_worker_count() {
    const auto count = std::thread::hardware_concurrency();
    return count == 0 ? 1 : static_cast<std::size_t>(count);
}

std::optional<std::size_t> parse_top_k(std::string_view input) {
    if (input.empty()) {
        return std::nullopt;
    }

    std::size_t value{0};

    const auto [ptr, ec] = std::from_chars(
        input.data(),
        input.data() + input.size(),
        value
    );

    if (ec != std::errc{} || ptr != input.data() + input.size() || value == 0) {
        return std::nullopt;
    }

    return value;
}

std::optional<std::size_t> calculate_pair_count(std::size_t file_count) {
    if (file_count < 2) {
        return 0;
    }

    std::size_t lhs = file_count;
    std::size_t rhs = file_count - 1;

    if (lhs % 2 == 0) {
        lhs /= 2;
    } else {
        rhs /= 2;
    }

    if (lhs > std::numeric_limits<std::size_t>::max() / rhs) {
        return std::nullopt;
    }

    return lhs * rhs;
}

void print_banner() {
    constexpr const char* reset = "\033[0m";
    constexpr const char* cyan = "\033[38;5;45m";
    constexpr const char* blue = "\033[38;5;39m";
    constexpr const char* magenta = "\033[38;5;201m";
    constexpr const char* yellow = "\033[38;5;220m";
    constexpr const char* orange = "\033[38;5;208m";
    constexpr const char* gray = "\033[38;5;245m";
    constexpr const char* white = "\033[38;5;255m";

    std::cout << '\n';

    std::cout << yellow  << "                                                                         \n";
    std::cout << cyan    << "                  BBBB    SSSS   IIII   M   M                         \n";
    std::cout << blue    << "                  B   B  S        II    MM MM                         \n";
    std::cout << magenta << "                  BBBB    SSS     II    M M M                         \n";
    std::cout << yellow  << "                  B   B      S    II    M   M                         \n";
    std::cout << orange  << "                  BBBB   SSSS    IIII   M   M                         \n";
    std::cout << cyan    << "                                                                         \n";

    std::cout << '\n';
    std::cout << white << "                   BINARY SIMILARITY ENGINE\n" << reset;
    std::cout << gray << "                      C++23  |  ELF / PE\n" << reset;
    std::cout << '\n';

    std::cout << cyan << "Version: " << reset << BSIM_VERSION
              << gray << "    |    " << reset
              << cyan << "Available workers: " << reset << default_worker_count()
              << "\n\n";
}

void print_help() {
    std::cout << "Usage:\n";
    std::cout << "  bsim                              Interactive mode\n";
    std::cout << "  bsim -h                           Show help\n";
    std::cout << "  bsim --help                       Show help\n";
    std::cout << "  bsim --version                    Show version\n";
    std::cout << "  bsim metrics                      Explain analysis metrics\n";
    std::cout << "  bsim analyze <file>               Analyze one binary\n";
    std::cout << "  bsim compare <file1> <file2>       Compare two binaries\n";
    std::cout << "  bsim corpus <directory>            Retain top " << default_top_k << " comparisons\n";
    std::cout << "  bsim corpus <directory> --top N    Retain top N comparisons\n";
    std::cout << "  bsim corpus <directory> --all      Retain all comparisons\n";
}

int analyze_command(const std::filesystem::path& path) {
    const auto result = analyze_binary(path);

    if (!result) {
        std::cerr << "Analysis failed: " << result.error().message() << '\n';
        return 1;
    }

    print_analysis_panel(*result);

    return 0;
}

int compare_command(const std::filesystem::path& lhs_path, const std::filesystem::path& rhs_path) {
    const auto lhs = analyze_binary(lhs_path);
    const auto rhs = analyze_binary(rhs_path);

    if (!lhs) {
        std::cerr << "Failed to analyze " << lhs_path << ": " << lhs.error().message() << '\n';
        return 1;
    }

    if (!rhs) {
        std::cerr << "Failed to analyze " << rhs_path << ": " << rhs.error().message() << '\n';
        return 1;
    }

    const auto result = compare_binary_images(*lhs, *rhs);

    print_similarity_panel(result);

    return 0;
}

int corpus_command(const std::filesystem::path& directory, std::optional<std::size_t> top_k = default_top_k) {
    if (!std::filesystem::is_directory(directory)) {
        std::cerr << "Not a directory: " << directory << '\n';
        return 1;
    }

    std::vector<std::filesystem::path> paths;

    for (const auto& entry : std::filesystem::directory_iterator{directory}) {
        if (entry.is_regular_file()) {
            paths.push_back(entry.path());
        }
    }

    std::sort(paths.begin(), paths.end());

    if (paths.empty()) {
        std::cerr << "No files found in directory\n";
        return 1;
    }

    if (paths.size() > corpus_warning_threshold) {
        const auto pair_count = calculate_pair_count(paths.size());

        std::cout << '\n';
        std::cout << "Warning: corpus contains " << paths.size() << " files.\n";

        if (pair_count) {
            std::cout << "This requires up to " << *pair_count << " pairwise comparisons.\n";
        } else {
            std::cout << "This corpus exceeds the supported pair count.\n";
            return 1;
        }

        if (top_k) {
            std::cout << "Only the top " << *top_k << " results will be retained.\n";
        } else {
            std::cout << "All comparison results will be retained in memory.\n";
        }

        std::cout << "Large corpora may require significant memory and processing time.\n";
        std::cout << "Continue? [y/N]: ";

        std::string response;
        std::getline(std::cin, response);

        if (response != "y" && response != "Y") {
            std::cout << "Corpus analysis canceled.\n";
            return 0;
        }
    }

    const std::size_t workers = default_worker_count();

    auto analysis_results = analyze_batch(paths, workers);

    std::vector<BinaryImage> images;
    images.reserve(analysis_results.size());

    for (auto& result : analysis_results) {
        if (result) {
            images.push_back(std::move(*result));
        }
    }

    std::cout << '\n';
    std::cout << "Analyzed " << images.size() << " of " << paths.size() << " files\n";

    if (images.size() < 2) {
        return 0;
    }

    std::cout << "Worker threads requested: " << workers << '\n';

    if (top_k) {
        std::cout << "Result mode: Top " << *top_k << '\n';
    } else {
        std::cout << "Result mode: All comparisons\n";
    }

    const auto comparisons = top_k
        ? compare_batch_top_k(images, workers, *top_k)
        : compare_batch(images, workers);

    std::cout << "Retained comparisons: " << comparisons.size() << '\n';

    print_corpus_panel(comparisons, images);

    return 0;
}

std::string prompt_path(const std::string& prompt) {
    std::cout << prompt;

    std::string path;
    std::getline(std::cin, path);

    return path;
}

void interactive_menu() {
    while (true) {
        print_banner();

        std::cout << "[1] Analyze Binary\n";
        std::cout << "[2] Compare Binaries\n";
        std::cout << "[3] Analyze Corpus\n";
        std::cout << "[4] Explain Metrics\n";
        std::cout << "[5] Help\n";
        std::cout << "[0] Exit\n";
        std::cout << '\n';
        std::cout << "Select an option: ";

        std::string choice;

        if (!std::getline(std::cin, choice)) {
            return;
        }

        if (choice == "1") {
            const auto path = prompt_path("Binary path: ");
            analyze_command(path);
        } else if (choice == "2") {
            const auto lhs = prompt_path("First binary: ");
            const auto rhs = prompt_path("Second binary: ");
            compare_command(lhs, rhs);
        } else if (choice == "3") {
            const auto directory = prompt_path("Corpus directory: ");

            std::cout << "Number of results to retain [default: "
                      << default_top_k << ", or 'all']: ";

            std::string input;

            if (!std::getline(std::cin, input)) {
                return;
            }

            if (input.empty()) {
                corpus_command(directory);
            } else if (input == "all" || input == "ALL") {
                corpus_command(directory, std::nullopt);
            } else {
                const auto top_k = parse_top_k(input);

                if (!top_k) {
                    std::cerr << "Invalid result limit. Enter a positive integer or 'all'.\n";
                } else {
                    corpus_command(directory, top_k);
                }
            }
        } else if (choice == "4") {
            print_metrics_help();
        } else if (choice == "5") {
            std::cout << '\n';
            print_help();
        } else if (choice == "0") {
            std::cout << "Exiting BSIM.\n";
            return;
        } else {
            std::cout << "Invalid option.\n";
        }

        std::cout << '\n';
        std::cout << "Press Enter to continue...";

        std::string pause;

        if (!std::getline(std::cin, pause)) {
            return;
        }
    }
}

} // namespace

int run(int argc, char* argv[]) {
    if (argc == 1) {
        interactive_menu();
        return 0;
    }

    const std::string_view command{argv[1]};

    if (command == "-h" || command == "--help") {
        print_help();
        return 0;
    }

    if (command == "--version") {
        std::cout << "bsim " << BSIM_VERSION << '\n';
        return 0;
    }

    if (command == "metrics") {
        print_metrics_help();
        return 0;
    }

    if (command == "analyze" && argc == 3) {
        return analyze_command(argv[2]);
    }

    if (command == "compare" && argc == 4) {
        return compare_command(argv[2], argv[3]);
    }

    if (command == "corpus") {
        if (argc == 3) {
            return corpus_command(argv[2]);
        }

        if (argc == 4 && std::string_view{argv[3]} == "--all") {
            return corpus_command(argv[2], std::nullopt);
        }

        if (argc == 5 && std::string_view{argv[3]} == "--top") {
            const auto top_k = parse_top_k(argv[4]);

            if (!top_k) {
                std::cerr << "Invalid Top-K limit. Enter a positive integer.\n";
                return 1;
            }

            return corpus_command(argv[2], top_k);
        }
    }

    std::cerr << "Invalid command or arguments.\n\n";
    print_help();

    return 1;
}

} // namespace bsim::cli