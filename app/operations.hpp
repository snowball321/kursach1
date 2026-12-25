#pragma once

#include "binary_file.hpp"

#include <functional>
#include <vector>

using StudentPredicate = std::function<bool(const Student&)>;

struct GroupReport {
    std::size_t students = 0;
    double firstAverage = 0;
    double secondAverage = 0;
    std::size_t firstExcellent = 0;
    std::size_t secondExcellent = 0;
    std::size_t improved = 0;
    std::size_t declined = 0;
};

class StudentRecords {
public:
    explicit StudentRecords(const std::filesystem::path& directory);

    StudentFile source;
    StudentFile honors;

    void add(const Student& student) const;
    void editStudent(std::size_t row, const StudentPredicate& matches,
                     const std::string& fullName, const std::vector<int>& grades) const;
    std::size_t erase(const StudentPredicate& matches) const;
    std::size_t exportHonors() const;
    GroupReport report(const StudentPredicate& matches) const;
};
