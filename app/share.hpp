#pragma once

#include <filesystem>

class QWidget;
void showDownloadCode(QWidget* parent, const std::filesystem::path& profile);
