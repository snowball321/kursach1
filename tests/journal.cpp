#include "auth.hpp"
#include "operations.hpp"

#include <QTemporaryDir>
#include <stdexcept>

void check(bool value) {
    if (!value) throw std::runtime_error("Проверка журнала не пройдена.");
}

int main() {
    QTemporaryDir directory;
    check(directory.isValid());
    const auto root = std::filesystem::u8path(directory.path().toStdString());
    const auto accounts = root / "account.bin";
    createAccount(accounts, "Ivan", "test-password");
    createAccount(accounts, "Olga", "another-password");
    check(authenticate(accounts, "Ivan", "test-password"));
    check(!authenticate(accounts, "Ivan", "another-password"));
    try {
        createAccount(accounts, "IVAN", "test-password");
        check(false);
    } catch (const std::invalid_argument&) {}

    const auto lengths = root / "lengths.bin";
    for (const std::string& password : {std::string("абвгдеж"), std::string(129, 'a')}) {
        try {
            createAccount(lengths, "shortOrLong", password);
            check(false);
        } catch (const std::invalid_argument&) {}
    }
    createAccount(lengths, "eight", "абвгдежз");
    check(authenticate(lengths, "eight", "абвгдежз"));
    std::string longest;
    for (int i = 0; i < 128; ++i) longest += "я";
    createAccount(lengths, "longest", longest);
    check(authenticate(lengths, "longest", longest));

    const auto path = profileDirectory(root, "Ivan");
    StudentRecords first(path);
    first.add({"АБ520", "Иванов Иван", {5, 4}, {4, 4, 4}});
    first.add({"АБ521", "Петрова Анна", {5, 5}, {5, 5}});
    first.add({"АБ520", "Сидоров Павел", {3}, {4, 4}});
    StudentRecords second(profileDirectory(root, "Olga"));
    check(!second.source.exists());
    const auto group = [](const Student& s) { return s.group == "АБ520"; };
    const auto report = first.report(group);
    check(report.students == 2 && report.firstAverage == 3.75 && report.secondAverage == 4);
    check(report.improved == 1 && report.declined == 1);
    check(first.exportHonors() == 1 && !second.honors.exists());
    first.editStudent(1, group, "Иванов Иван Петрович", {5});
    check(first.erase(group) == 2);
    StudentRecords reopened(path);
    check(reopened.report([](const Student&) { return true; }).students == 1);
    check(reopened.exportHonors() == 1);
}
