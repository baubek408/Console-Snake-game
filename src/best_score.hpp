#pragma once

#include <filesystem>

// The best score is kept in ~/.local/share/console-snake/best_score
// (or under $XDG_DATA_HOME if it is set).
std::filesystem::path defaultBestScoreFile();

int loadBestScore(const std::filesystem::path& file);  // 0 if missing or unreadable
bool saveBestScore(const std::filesystem::path& file, int score);
