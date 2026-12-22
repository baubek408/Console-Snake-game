#include "best_score.hpp"

#include <cstdlib>
#include <fstream>
#include <system_error>

std::filesystem::path defaultBestScoreFile() {
    std::filesystem::path base;
    if (const char* data = std::getenv("XDG_DATA_HOME"); data != nullptr && *data != '\0') {
        base = data;
    } else if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') {
        base = std::filesystem::path(home) / ".local" / "share";
    } else {
        base = ".";
    }
    return base / "console-snake" / "best_score";
}

int loadBestScore(const std::filesystem::path& file) {
    std::ifstream in(file);
    int score = 0;
    if (in >> score && score > 0) {
        return score;
    }
    return 0;
}

bool saveBestScore(const std::filesystem::path& file, int score) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    const std::filesystem::path temporary = file.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!(out << score << '\n')) {
            return false;
        }
    }
    std::filesystem::rename(temporary, file, error);  // all at once: never half written
    return !error;
}
