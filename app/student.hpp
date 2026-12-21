#pragma once

#include <string>
#include <vector>

constexpr int maxExams = 32;
constexpr int maxGroupBytes = 40;
constexpr int maxNameBytes = 180;

struct Student {
    std::string group;
    std::string fullName;
    std::vector<int> firstSemester;
    std::vector<int> secondSemester;
};

std::string normalizeGroup(const std::string& text);
std::string normalizeName(const std::string& text);
std::vector<int> parseGrades(const std::string& text);
bool validGrades(const std::vector<int>& grades);
int compareAverages(const std::vector<int>& left, const std::vector<int>& right);
double average(const std::vector<int>& grades);
bool onlyFives(const std::vector<int>& grades);
bool isHonorsStudent(const Student& student);
bool resultsDeclined(const Student& student);
