// Finds short social clips in a long interview with help from an AI chat.
// Step 1 writes the prompt. Step 2 checks the answer and writes an edit list.
#include "clips.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <set>

namespace {

const char* kHelp =
    "Step 1  clipfinder prompt TRANSCRIPT.srt [--count 3] [--min 15] [--max 45]\n"
    "        Prints a prompt. Paste it into any AI chat and save the reply as a text file.\n\n"
    "Step 2  clipfinder check TRANSCRIPT.srt REPLY.txt --video NAME.mp4 --fps 29.97 --out clips.edl\n"
    "        [--min 15] [--max 45]\n"
    "        Rejects bad suggestions and writes the good ones as an edit list.\n";

int toCount(const std::string& text) {
    try {
        std::size_t used = 0;
        int value = std::stoi(text, &used);
        if (used == text.size() && value > 0 && value <= 3600) return value;
    } catch (const std::logic_error&) {
    }
    throw std::invalid_argument("'" + text + "' is not a whole number from 1 to 3600");
}

std::ifstream open(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);
    return file;
}

int run(int argc, char** argv) {
    std::string command = argc > 1 ? argv[1] : "";
    int files = command == "prompt" ? 1 : command == "check" ? 2 : 0;
    if (files == 0 || argc < 2 + files) {
        std::cout << kHelp;
        return 2;
    }
    std::map<std::string, std::string> options = {{"--count", "3"}, {"--min", "15"}, {"--max", "45"}};
    const std::set<std::string> allowed = command == "prompt"
        ? std::set<std::string>{"--count", "--min", "--max"}
        : std::set<std::string>{"--video", "--fps", "--out", "--min", "--max"};
    for (int i = 2 + files; i < argc; i += 2) {
        if (!allowed.count(argv[i])) throw std::invalid_argument("Unknown option " + std::string(argv[i]));
        if (i + 1 == argc) throw std::invalid_argument(std::string(argv[i]) + " needs a value");
        options[argv[i]] = argv[i + 1];
    }
    int minimum = toCount(options["--min"]), maximum = toCount(options["--max"]);
    if (minimum > maximum) throw std::invalid_argument("--min is larger than --max");

    std::ifstream transcript = open(argv[2]);
    std::vector<Caption> captions = readSrt(transcript);
    if (command == "prompt") {
        std::cout << makePrompt(captions, toCount(options["--count"]), minimum, maximum);
        return 0;
    }

    for (const char* name : {"--video", "--fps", "--out"})
        if (options[name].empty()) throw std::invalid_argument(std::string("Missing ") + name);
    FrameRate rate = readFrameRate(options["--fps"]);
    std::ifstream reply = open(argv[3]);
    Review review = reviewReply(reply, captions, minimum, maximum);

    std::cout << "Accepted: " << review.accepted.size() << "\n";
    for (const Clip& c : review.accepted)
        std::cout << "  " << showTime(c.start) << " to " << showTime(c.end) << "  " << c.title << "\n";
    std::cout << "Rejected: " << review.rejected.size() << "\n";
    for (const std::string& r : review.rejected) std::cout << "  " << r << "\n";
    if (review.accepted.empty()) {
        std::cout << "Nothing to write.\n";
        return 1;
    }
    std::ofstream out(options["--out"]);
    out << makeEdl(review.accepted, options["--video"], rate);
    out.close();
    if (!out) throw std::runtime_error("Cannot write " + options["--out"]);
    std::cout << "Saved " << options["--out"] << "\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 2;
    }
}
