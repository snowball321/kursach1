#include "operations.hpp"

#include <stdexcept>

StudentRecords::StudentRecords(const std::filesystem::path& directory)
    : source(directory / "students.bin", "STUD"),
      honors(directory / "honors.bin", "HONR") {}

void StudentRecords::add(const Student& student) const {
    source.replace([&](const StudentFile::WriteStudent& write) {
        if (source.exists()) {
            source.visit([&](std::size_t, const Student& current) { write(current); });
        }
        write(student);
    });
}

void StudentRecords::editStudent(std::size_t row, const StudentPredicate& matches,
                                 const std::string& fullName, const std::vector<int>& grades) const {
    source.replace([&](const StudentFile::WriteStudent& write) {
        bool changed = false;
        source.visit([&](std::size_t currentRow, const Student& student) {
            if (currentRow == row && matches(student)) {
                write({student.group, fullName, student.firstSemester, grades});
                changed = true;
            } else {
                write(student);
            }
        });
        if (!changed) {
            throw std::runtime_error("выбранная запись не найдена");
        }
    });
}

std::size_t StudentRecords::erase(const StudentPredicate& matches) const {
    std::size_t removed = 0;
    source.replace([&](const StudentFile::WriteStudent& write) {
        source.visit([&](std::size_t, const Student& student) {
            if (matches(student)) {
                ++removed;
            } else {
                write(student);
            }
        });
    });
    return removed;
}

std::size_t StudentRecords::exportHonors() const {
    std::size_t exported = 0;
    honors.replace([&](const StudentFile::WriteStudent& write) {
        source.visit([&](std::size_t, const Student& student) {
            if (isHonorsStudent(student)) {
                write(student);
                ++exported;
            }
        });
    });
    return exported;
}

GroupReport StudentRecords::report(const StudentPredicate& matches) const {
    GroupReport report;
    source.visit([&](std::size_t, const Student& student) {
        if (!matches(student)) {
            return;
        }
        ++report.students;
        report.firstAverage += average(student.firstSemester);
        report.secondAverage += average(student.secondSemester);
        report.firstExcellent += onlyFives(student.firstSemester);
        report.secondExcellent += onlyFives(student.secondSemester);

        const int change = compareAverages(student.secondSemester, student.firstSemester);
        if (change > 0) {
            ++report.improved;
        } else if (change < 0) {
            ++report.declined;
        }
    });
    if (report.students != 0) {
        report.firstAverage /= report.students;
        report.secondAverage /= report.students;
    }
    return report;
}
