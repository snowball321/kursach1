#pragma once

#include "student.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <string>

bool fileExists(const std::filesystem::path& file);
void replaceBinaryFile(const std::filesystem::path& file,
                       const std::function<void(std::ostream&)>& write);

class StudentFile {
public:
    using Visitor = std::function<void(std::size_t, const Student&)>;
    using WriteStudent = std::function<void(const Student&)>;

    using WriteRecords = std::function<void(const WriteStudent&)>;

    StudentFile(std::filesystem::path filename, std::string magic);
    bool exists() const;
    void visit(const Visitor& visitRecord) const;
    void replace(const WriteRecords& writeRecords) const;

private:
    std::filesystem::path filename_;
    std::string magic_;
};
