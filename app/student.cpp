#include "student.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace {
std::uint32_t nextCharacter(const std::string& text, std::size_t& position) {
    const auto first = static_cast<unsigned char>(text[position++]);
    if (first < 0x80) {
        return first;
    }
    // Для полей нужны только двухбайтовые буквы кириллицы и апостроф U+2019.
    if (first == 0xE2 && text.compare(position, 2, "\x80\x99") == 0) {
        position += 2;
        return 0x2019;
    }
    if ((first == 0xD0 || first == 0xD1) && position < text.size()) {
        const auto second = static_cast<unsigned char>(text[position]);
        if (second >= 0x80 && second <= 0xBF) {
            ++position;
            return ((first & 0x1F) << 6) | (second & 0x3F);
        }
    }
    throw std::invalid_argument("Недопустимые символы.");
}

bool isLetter(std::uint32_t character) {
    return (character >= 'A' && character <= 'Z')
        || (character >= 'a' && character <= 'z')
        || (character >= 0x0410 && character <= 0x044F)
        || character == 0x0401 || character == 0x0451;
}

std::string normalizeField(const std::string& text, bool group) {
    std::string result;
    bool pendingSpace = false;
    bool hasWordCharacter = false;
    for (std::size_t position = 0; position < text.size();) {
        const auto start = position;
        const auto character = nextCharacter(text, position);
        if (character == ' ' || character == '\t') {
            pendingSpace = !result.empty();
            continue;
        }
        const bool letterOrDigit = isLetter(character)
            || (group && character >= '0' && character <= '9');
        const bool separator = character == '-'
            || (group && (character == '_' || character == '/' || character == '.'))
            || (!group && (character == '\'' || character == 0x2019));
        if (!letterOrDigit && (!separator || pendingSpace || !hasWordCharacter)) {
            throw std::invalid_argument("Недопустимые символы или разделители.");
        }
        if (pendingSpace) {
            if (!hasWordCharacter) {
                throw std::invalid_argument("Лишний пробел после разделителя.");
            }
            result += ' ';
        }
        result.append(text, start, position - start);
        hasWordCharacter = letterOrDigit;
        pendingSpace = false;
    }
    const auto limit = static_cast<std::size_t>(group ? maxGroupBytes : maxNameBytes);
    if (!hasWordCharacter || result.size() > limit) {
        throw std::invalid_argument("Пустое значение, лишний разделитель или превышение длины.");
    }
    return result;
}

int total(const std::vector<int>& grades) {
    return std::accumulate(grades.begin(), grades.end(), 0);
}
} // namespace

std::string normalizeGroup(const std::string& text) {
    return normalizeField(text, true);
}

std::string normalizeName(const std::string& text) {
    return normalizeField(text, false);
}

std::vector<int> parseGrades(const std::string& text) {
    std::istringstream input(text);
    std::vector<int> grades;
    std::string token;
    while (input >> token) {
        if (token.size() != 1 || token[0] < '2' || token[0] > '5' || grades.size() == maxExams) {
            throw std::invalid_argument("Введите от 1 до 32 оценок от 2 до 5 через пробел.");
        }
        grades.push_back(token[0] - '0');
    }
    if (grades.empty()) {
        throw std::invalid_argument("Введите хотя бы одну оценку за семестр.");
    }
    return grades;
}

bool validGrades(const std::vector<int>& grades) {
    return !grades.empty() && grades.size() <= maxExams
        && std::all_of(grades.begin(), grades.end(), [](int grade) {
            return grade >= 2 && grade <= 5;
        });
}

int compareAverages(const std::vector<int>& left, const std::vector<int>& right) {
    // Сравниваем средние без округления и учитываем разное число экзаменов.
    return total(left) * static_cast<int>(right.size())
         - total(right) * static_cast<int>(left.size());
}

double average(const std::vector<int>& grades) {
    return static_cast<double>(total(grades)) / grades.size();
}

bool onlyFives(const std::vector<int>& grades) {
    return !grades.empty() && std::all_of(grades.begin(), grades.end(), [](int grade) {
        return grade == 5;
    });
}

bool isHonorsStudent(const Student& student) {
    return onlyFives(student.firstSemester) && onlyFives(student.secondSemester);
}

bool resultsDeclined(const Student& student) {
    return compareAverages(student.secondSemester, student.firstSemester) < 0;
}
