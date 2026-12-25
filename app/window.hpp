#pragma once

#include "operations.hpp"

#include <QMainWindow>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class StudentWindow : public QMainWindow {
public:
    explicit StudentWindow(const std::filesystem::path& dataDirectory, const QString& login);

    bool logoutRequested() const { return logoutRequested_; }

private:
    bool logoutRequested_ = false;
    QWidget* createStudentsPage();
    QWidget* createReportPage();
    QWidget* createHonorsPage();
    void run(const std::function<void()>& action);
    void refreshStudents();
    void fillGroupChoices();
    void showStudents();
    void showReport();
    void showHonors();
    void addStudent();
    void editStudent();
    void deleteByName();

    StudentRecords records_;
    QComboBox* groupFilter_ = nullptr;
    QLineEdit* nameFilter_ = nullptr;
    QComboBox* semesterFilter_ = nullptr;
    QComboBox* minimumFilter_ = nullptr;
    QCheckBox* declineFilter_ = nullptr;
    QTableWidget* students_ = nullptr;
    QPushButton* editButton_ = nullptr;
    QPushButton* deleteButton_ = nullptr;
    QLabel* studentsCount_ = nullptr;
    QComboBox* reportGroup_ = nullptr;
    QLabel* reportCount_ = nullptr;
    QTableWidget* report_ = nullptr;
    QLabel* trends_ = nullptr;
    QTableWidget* honors_ = nullptr;
    QLabel* honorsCount_ = nullptr;
};
