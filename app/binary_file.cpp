#include "binary_file.hpp"

#include <cerrno>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <system_error>
#include <utility>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {
void syncFile(const fs::path& file) {
#ifdef _WIN32
    const auto handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("не удалось открыть временный файл для сброса на диск");
    }
    const bool success = FlushFileBuffers(handle);
    CloseHandle(handle);
#else
    const int descriptor = open(file.c_str(), O_WRONLY);
    if (descriptor == -1) {
        throw std::runtime_error("не удалось открыть временный файл для сброса на диск");
    }
    int result;
    do {
        result = fsync(descriptor);
    } while (result == -1 && errno == EINTR);
    const bool success = result == 0;
    close(descriptor);
#endif
    if (!success) {
        throw std::runtime_error("не удалось сбросить временный файл на диск");
    }
}

void commitFile(const fs::path& temporary, const fs::path& file) {
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), file.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
    }
#else
    fs::rename(temporary, file);
#endif
}

void readExact(std::istream& input, char* data, std::streamsize size) {
    if (!input.read(data, size)) {
        if (input.bad()) {
            throw std::runtime_error("ошибка чтения");
        }
        throw std::runtime_error("неполная запись или заголовок");
    }
}

int readByte(std::istream& input) {
    char byte = 0;
    readExact(input, &byte, 1);
    return static_cast<unsigned char>(byte);
}

std::string readText(std::istream& input, int size, int maximum) {
    if (size <= 0 || size > maximum) {
        throw std::runtime_error("неверная длина текстового поля");
    }
    std::string text(static_cast<std::size_t>(size), '\0');
    readExact(input, text.data(), size);
    return text;
}

std::vector<int> readGrades(std::istream& input) {
    const int count = readByte(input);
    if (count < 1 || count > maxExams) {
        throw std::runtime_error("неверное количество оценок");
    }
    std::vector<int> grades;
    grades.reserve(count);
    for (int i = 0; i < count; ++i) {
        grades.push_back(readByte(input));
    }
    if (!validGrades(grades)) {
        throw std::runtime_error("недопустимые значения оценок");
    }
    return grades;
}

void writeText(std::ostream& output, const std::string& text) {
    output.put(static_cast<char>(text.size()));
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

void writeGrades(std::ostream& output, const std::vector<int>& grades) {
    output.put(static_cast<char>(grades.size()));
    for (int grade : grades) {
        output.put(static_cast<char>(grade));
    }
}

Student readStudent(std::istream& input, int groupLength) {
    auto group = readText(input, groupLength, maxGroupBytes);
    auto name = readText(input, readByte(input), maxNameBytes);
    if (group != normalizeGroup(group) || name != normalizeName(name)) {
        throw std::runtime_error("текстовое поле записано в неверном формате");
    }
    return {std::move(group), std::move(name), readGrades(input), readGrades(input)};
}

void writeStudent(std::ostream& output, const Student& student) {
    writeText(output, student.group);
    writeText(output, student.fullName);
    writeGrades(output, student.firstSemester);
    writeGrades(output, student.secondSemester);
}
} // namespace

bool fileExists(const fs::path& file) {
    std::error_code error;
    const auto status = fs::symlink_status(file, error);
    if (status.type() == fs::file_type::not_found) {
        return false;
    }
    if (error) {
        throw std::runtime_error(file.u8string() + ": нет доступа к сведениям о файле");
    }
    if (!fs::is_regular_file(status)) {
        throw std::runtime_error(file.u8string() + ": ожидается обычный файл");
    }
    return true;
}

void replaceBinaryFile(const fs::path& file,
                       const std::function<void(std::ostream&)>& write) {
    auto temporary = file;
    temporary += ".tmp";
    bool opened = false;
    try {
        fileExists(file);
        fileExists(temporary);
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw std::runtime_error("нет доступа к временному файлу");
        }
        opened = true;
        output.exceptions(std::ios::failbit | std::ios::badbit);
        write(output);
        output.close();
        syncFile(temporary);
        // Переименование в том же каталоге выполняется после закрытия и записи файла.
        commitFile(temporary, file);
    } catch (...) {
        if (opened) {
            std::error_code ignored;
            fs::remove(temporary, ignored);
        }
        throw;
    }
}

StudentFile::StudentFile(std::filesystem::path filename, std::string magic)
    : filename_(std::move(filename)), magic_(std::move(magic)) {}

bool StudentFile::exists() const {
    return fileExists(filename_);
}

void StudentFile::visit(const Visitor& visitRecord) const {
    std::ifstream input;
    try {
        if (!exists()) {
            throw std::runtime_error("файл отсутствует");
        }
        input.open(filename_, std::ios::binary);
        if (!input) {
            throw std::runtime_error("не удалось открыть файл для чтения");
        }
        std::string magic(magic_.size(), '\0');
        readExact(input, magic.data(), static_cast<std::streamsize>(magic.size()));
        if (magic != magic_ || readByte(input) != 1) {
            throw std::runtime_error("неверный заголовок или версия файла");
        }
    } catch (const std::exception& error) {
        throw std::runtime_error(filename_.u8string() + ": " + error.what());
    }
    std::size_t row = 0;
    while (true) {
        Student student;
        try {
            const int groupLength = input.get();
            if (groupLength == std::char_traits<char>::eof()) {
                if (input.eof() && !input.bad()) {
                    return;
                }
                throw std::runtime_error("ошибка чтения");
            }
            student = readStudent(input, groupLength);
        } catch (const std::exception& error) {
            throw std::runtime_error(filename_.u8string() + ", запись "
                                     + std::to_string(row + 1) + ": " + error.what());
        }
        visitRecord(++row, student);
    }
}

void StudentFile::replace(const WriteRecords& writeRecords) const {
    try {
        replaceBinaryFile(filename_, [&](std::ostream& output) {
            output.write(magic_.data(), static_cast<std::streamsize>(magic_.size()));
            output.put(1);
            writeRecords([&](const Student& student) { writeStudent(output, student); });
        });
    } catch (const std::exception& error) {
        throw std::runtime_error(filename_.u8string() + ", запись не выполнена: " + error.what());
    }
}
