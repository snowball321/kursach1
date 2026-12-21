#include "window.hpp"
#include "share.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QPixmap>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include <stdexcept>

namespace {
const QLocale russian(QLocale::Russian);
constexpr int rowRole = Qt::UserRole;

QString text(const std::string& value) {
    return QString::fromStdString(value);
}

// Храним ФИО в прежнем формате для совместимости со старыми записями.
struct NameFields {
    QLineEdit* lastName = new QLineEdit;
    QLineEdit* firstName = new QLineEdit;
    QLineEdit* patronymic = new QLineEdit;

    explicit NameFields(QFormLayout& form, const QString& fullName = {}) {
        lastName->setPlaceholderText("Иванов");
        firstName->setPlaceholderText("Иван");
        patronymic->setPlaceholderText("Необязательно");
        lastName->setText(fullName.section(' ', 0, 0));
        firstName->setText(fullName.section(' ', 1, 1));
        patronymic->setText(fullName.section(' ', 2));
        form.addRow("Фамилия", lastName);
        form.addRow("Имя", firstName);
        form.addRow("Отчество", patronymic);
    }

    std::string fullName(const QString& original = {}) const {
        const auto last = lastName->text().simplified();
        const auto first = firstName->text().simplified();
        const auto middle = patronymic->text().simplified();
        if (last.isEmpty()) {
            throw std::invalid_argument("Введите фамилию.");
        }
        if (first.isEmpty() && middle.isEmpty() && last == original) {
            return original.toStdString();
        }
        if (first.isEmpty()) {
            throw std::invalid_argument("Введите имя.");
        }
        if (last.contains(' ') || first.contains(' ')) {
            throw std::invalid_argument("Введите фамилию и имя в отдельных полях. Для двойных имён можно использовать дефис.");
        }
        return normalizeName((last + " " + first + " " + middle).trimmed().toStdString());
    }
};

QString number(double value) {
    return russian.toString(value, 'f', 2);
}

QString gradeList(const std::vector<int>& grades) {
    QStringList values;
    for (int grade : grades) {
        values.append(QString::number(grade));
    }
    return values.join(' ');
}

class NumericCell : public QTableWidgetItem {
public:
    explicit NumericCell(double value) : QTableWidgetItem(number(value)), value_(value) {
        setTextAlignment(Qt::AlignCenter);
    }

    bool operator<(const QTableWidgetItem& other) const override {
        const auto* cell = dynamic_cast<const NumericCell*>(&other);
        return cell ? value_ < cell->value_ : QTableWidgetItem::operator<(other);
    }

private:
    double value_;
};

QTableWidget* makeTable(const QStringList& columns) {
    auto* table = new QTableWidget(0, columns.size());
    table->setHorizontalHeaderLabels(columns);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(38);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    return table;
}

QTableWidget* studentTable() {
    auto* table = makeTable({"Группа", "Ф. И. О.", "Оценки · 1 семестр", "Оценки · 2 семестр",
                            "Средний · 1", "Средний · 2", "Динамика"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    for (int column : {1, 2, 3}) {
        table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Stretch);
    }
    return table;
}

void appendStudent(QTableWidget* table, std::size_t fileRow, const Student& student) {
    const int row = table->rowCount();
    table->insertRow(row);
    auto* group = new QTableWidgetItem(text(student.group));
    group->setData(rowRole, QVariant::fromValue<qulonglong>(fileRow));
    table->setItem(row, 0, group);
    table->setItem(row, 1, new QTableWidgetItem(text(student.fullName)));
    table->setItem(row, 2, new QTableWidgetItem(gradeList(student.firstSemester)));
    table->setItem(row, 3, new QTableWidgetItem(gradeList(student.secondSemester)));
    table->setItem(row, 4, new NumericCell(average(student.firstSemester)));
    table->setItem(row, 5, new NumericCell(average(student.secondSemester)));

    const int change = compareAverages(student.secondSemester, student.firstSemester);
    auto* trend = new QTableWidgetItem(change < 0 ? "Снижение" : change > 0 ? "Рост" : "Без изменений");
    if (change != 0) {
        trend->setForeground(QColor(change < 0 ? "#A03426" : "#09736A"));
    }
    table->setItem(row, 6, trend);
}

void setGroups(QComboBox* list, const QStringList& groups) {
    const QSignalBlocker block(list);
    const auto selected = list->currentText();
    list->clear();
    list->addItem("Все группы", QString{});
    for (const auto& group : groups) {
        list->addItem(group, group);
    }
    list->setCurrentIndex(qMax(0, list->findText(selected)));
}

QLabel* secondaryLabel() {
    auto* label = new QLabel;
    label->setObjectName("secondary");
    label->setWordWrap(true);
    return label;
}
} // namespace

StudentWindow::StudentWindow(const std::filesystem::path& dataDirectory, const QString& login)
    : records_(dataDirectory) {
    setWindowTitle("Зачётка · АВТФ НГТУ · Успеваемость студентов ИБ");
    setMinimumSize(890, 560);
    resize(1100, 690);

    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(24, 20, 24, 12);
    layout->setSpacing(14);

    auto* title = new QLabel("Успеваемость студентов");
    title->setObjectName("heading");
    auto* subtitle = secondaryLabel();
    subtitle->setText("Журнал преподавателя  ·  " + login);
    auto* header = new QVBoxLayout;
    header->setSpacing(2);
    header->setAlignment(Qt::AlignVCenter);
    header->addWidget(title);
    header->addWidget(subtitle);
    auto* share = new QPushButton("QR-код");
    share->setToolTip("Показать QR-код для скачивания программы");
    connect(share, &QPushButton::clicked, this, [this, dataDirectory] {
        showDownloadCode(this, dataDirectory);
    });
    auto* top = new QHBoxLayout;
    auto* brand = new QLabel;
    brand->setPixmap(QPixmap(":/resources/avtf.png").scaledToHeight(42, Qt::SmoothTransformation));
    top->setSpacing(24);
    top->addWidget(brand);
    top->addLayout(header, 1);
    auto* logout = new QPushButton("Выйти");
    logout->setToolTip("Выйти из аккаунта и вернуться к форме входа");
    connect(logout, &QPushButton::clicked, this, [this] {
        logoutRequested_ = true;
        close();
    });
    top->addWidget(logout);
    top->addWidget(share);
    layout->addLayout(top);

    auto* tabs = new QTabWidget;
    tabs->addTab(createStudentsPage(), "Студенты");
    tabs->addTab(createReportPage(), "Анализ по группам");
    tabs->addTab(createHonorsPage(), "Отличники за год");
    layout->addWidget(tabs, 1);
    setCentralWidget(central);
    run([&] {
        refreshStudents();
    });
}

QWidget* StudentWindow::createStudentsPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* filters = new QHBoxLayout;
    groupFilter_ = new QComboBox;
    nameFilter_ = new QLineEdit;
    nameFilter_->setPlaceholderText("Ф. И. О. целиком");
    semesterFilter_ = new QComboBox;
    semesterFilter_->addItems({"1-й семестр", "2-й семестр"});
    minimumFilter_ = new QComboBox;
    minimumFilter_->addItem("Любой средний балл", 0);
    for (int grade = 3; grade <= 5; ++grade) {
        minimumFilter_->addItem(QString("От %1 баллов").arg(grade), grade);
    }
    declineFilter_ = new QCheckBox("Только снижение");

    filters->addWidget(groupFilter_);
    filters->addWidget(nameFilter_, 1);
    filters->addWidget(semesterFilter_);
    filters->addWidget(minimumFilter_);
    filters->addWidget(declineFilter_);
    layout->addLayout(filters);

    students_ = studentTable();
    students_->setSortingEnabled(true);
    students_->sortByColumn(1, Qt::AscendingOrder);
    layout->addWidget(students_, 1);

    auto* actions = new QHBoxLayout;
    auto* add = new QPushButton("Добавить студента");
    add->setProperty("primary", true);
    editButton_ = new QPushButton("Изменить запись");
    deleteButton_ = new QPushButton("Удалить по Ф. И. О.");
    studentsCount_ = secondaryLabel();
    actions->addWidget(add);
    actions->addWidget(editButton_);
    actions->addWidget(deleteButton_);
    actions->addStretch();
    actions->addWidget(studentsCount_);
    layout->addLayout(actions);

    connect(add, &QPushButton::clicked, this, [this] { run([this] { addStudent(); }); });
    connect(editButton_, &QPushButton::clicked, this, [this] { run([this] { editStudent(); }); });
    connect(deleteButton_, &QPushButton::clicked, this, [this] { run([this] { deleteByName(); }); });
    connect(students_, &QTableWidget::itemSelectionChanged, this, [this] {
        const bool selected = students_->currentRow() >= 0 && !students_->selectedItems().empty();
        editButton_->setEnabled(selected);
        deleteButton_->setEnabled(selected);
    });
    const auto filterChanged = [this] { run([this] { showStudents(); }); };
    connect(groupFilter_, &QComboBox::currentIndexChanged, this, filterChanged);
    connect(nameFilter_, &QLineEdit::textChanged, this, filterChanged);
    connect(semesterFilter_, &QComboBox::currentIndexChanged, this, filterChanged);
    connect(minimumFilter_, &QComboBox::currentIndexChanged, this, filterChanged);
    connect(declineFilter_, &QCheckBox::toggled, this, filterChanged);
    return page;
}

QWidget* StudentWindow::createReportPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* filters = new QHBoxLayout;
    reportGroup_ = new QComboBox;
    reportCount_ = secondaryLabel();
    filters->addWidget(new QLabel("Группа"));
    filters->addWidget(reportGroup_);
    filters->addWidget(reportCount_, 1);
    layout->addLayout(filters);

    report_ = makeTable({"Семестр", "Средний балл", "Только пятёрки", "Доля отличников"});
    report_->setSelectionMode(QAbstractItemView::NoSelection);
    layout->addWidget(report_);
    trends_ = new QLabel;
    trends_->setObjectName("summary");
    trends_->setWordWrap(true);
    layout->addWidget(trends_);
    auto* definition = secondaryLabel();
    definition->setText("Средний балл группы — среднее индивидуальных баллов студентов. "
                        "Отличник за семестр получил пятёрки по всем экзаменам этого семестра.");
    layout->addWidget(definition);
    layout->addStretch();
    connect(reportGroup_, &QComboBox::currentIndexChanged, this,
            [this] { run([this] { showReport(); }); });
    return page;
}

QWidget* StudentWindow::createHonorsPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* actions = new QHBoxLayout;
    auto* exportButton = new QPushButton("Сохранить список");
    exportButton->setProperty("primary", true);
    honorsCount_ = secondaryLabel();
    actions->addWidget(exportButton);
    actions->addWidget(honorsCount_, 1);
    layout->addLayout(actions);
    honors_ = studentTable();
    layout->addWidget(honors_, 1);

    connect(exportButton, &QPushButton::clicked, this, [this] {
        run([this] {
            if (!records_.source.exists()) {
                statusBar()->showMessage("Сначала добавьте записи о студентах.", 6000);
                return;
            }
            records_.exportHonors();
            showHonors();
            statusBar()->showMessage("Список отличников сохранён в honors.bin.", 6000);
        });
    });
    return page;
}

void StudentWindow::run(const std::function<void()>& action) {
    try {
        action();
    } catch (const std::exception& error) {
        QMessageBox::warning(this, "Операция не выполнена", QString::fromUtf8(error.what()));
    }
}

void StudentWindow::fillGroupChoices() {
    QSet<QString> unique;
    if (records_.source.exists()) {
        records_.source.visit([&](std::size_t, const Student& student) {
            unique.insert(text(student.group));
        });
    }
    QStringList groups = unique.values();
    groups.sort();
    setGroups(groupFilter_, groups);
    setGroups(reportGroup_, groups);
}

void StudentWindow::refreshStudents() {
    fillGroupChoices();
    showStudents();
    showReport();
    showHonors();
}

void StudentWindow::showStudents() {
    const auto group = groupFilter_->currentData().toString();
    const auto name = nameFilter_->text().simplified();
    const int minimum = minimumFilter_->currentData().toInt();
    const std::vector<int> threshold{minimum};
    const bool second = semesterFilter_->currentIndex() == 1;
    const bool declined = declineFilter_->isChecked();
    students_->setSortingEnabled(false);
    students_->setRowCount(0);
    editButton_->setEnabled(false);
    deleteButton_->setEnabled(false);
    if (records_.source.exists()) {
        records_.source.visit([&](std::size_t row, const Student& student) {
            const auto& grades = second ? student.secondSemester : student.firstSemester;
            if ((group.isEmpty() || text(student.group) == group)
                && (name.isEmpty() || text(student.fullName) == name)
                && (minimum == 0 || compareAverages(grades, threshold) >= 0)
                && (!declined || resultsDeclined(student))) {
                appendStudent(students_, row, student);
            }
        });
    }
    students_->setSortingEnabled(true);
    studentsCount_->setText(QString("Записей: %1").arg(students_->rowCount()));
}

void StudentWindow::showReport() {
    report_->setRowCount(0);
    const auto group = reportGroup_->currentData().toString().toStdString();
    GroupReport result;
    if (records_.source.exists()) {
        result = records_.report([&](const Student& student) {
            return group.empty() || student.group == group;
        });
    }
    reportCount_->setText(QString("Студентов: %1").arg(result.students));
    if (result.students == 0) {
        trends_->setText("Нет данных для анализа.");
        return;
    }
    const auto addSemester = [&](const QString& semester, double average, std::size_t excellent) {
        const int row = report_->rowCount();
        report_->insertRow(row);
        report_->setItem(row, 0, new QTableWidgetItem(semester));
        report_->setItem(row, 1, new QTableWidgetItem(number(average)));
        report_->setItem(row, 2, new QTableWidgetItem(QString::number(excellent)));
        report_->setItem(row, 3,
                         new QTableWidgetItem(number(100.0 * excellent / result.students) + " %"));
    };
    addSemester("Первый", result.firstAverage, result.firstExcellent);
    addSemester("Второй", result.secondAverage, result.secondExcellent);
    trends_->setText(QString("Изменение среднего балла: %1   ·   Рост: %2   ·   Снижение: %3   ·   Без изменений: %4")
                         .arg(number(result.secondAverage - result.firstAverage))
                         .arg(result.improved).arg(result.declined)
                         .arg(result.students - result.improved - result.declined));
}

void StudentWindow::showHonors() {
    honors_->setRowCount(0);
    if (records_.source.exists()) {
        records_.source.visit([&](std::size_t row, const Student& student) {
            if (isHonorsStudent(student)) appendStudent(honors_, row, student);
        });
    }
    honorsCount_->setText(QString("Отличников за год: %1").arg(honors_->rowCount()));
}

void StudentWindow::addStudent() {
    QDialog dialog(this);
    dialog.setWindowTitle("Добавить студента");
    dialog.setMinimumWidth(470);
    auto* form = new QFormLayout(&dialog);
    const NameFields names(*form);
    auto* group = new QLineEdit;
    auto* first = new QLineEdit;
    auto* second = new QLineEdit;
    group->setPlaceholderText("АБ520");
    first->setPlaceholderText("Например, 5 4 5");
    second->setPlaceholderText("Например, 4 5");
    form->addRow("Группа", group);
    form->addRow("Оценки · 1 семестр", first);
    form->addRow("Оценки · 2 семестр", second);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText("Сохранить");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            const Student student{normalizeGroup(group->text().toStdString()),
                                  names.fullName(),
                                  parseGrades(first->text().toStdString()),
                                  parseGrades(second->text().toStdString())};
            records_.add(student);
            dialog.accept();
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, "Запись не сохранена", QString::fromUtf8(error.what()));
        }
    });
    if (dialog.exec() == QDialog::Accepted) {
        refreshStudents();
        statusBar()->showMessage("Запись добавлена.", 6000);
    }
}

void StudentWindow::editStudent() {
    const int selected = students_->currentRow();
    auto* group = students_->item(selected, 0);
    if (!group) {
        return;
    }
    const auto row = group->data(rowRole).toULongLong();
    const auto groupName = group->text().toStdString();
    const auto name = students_->item(selected, 1)->text();
    QDialog dialog(this);
    dialog.setWindowTitle("Изменить запись");
    dialog.setMinimumWidth(460);
    auto* form = new QFormLayout(&dialog);
    const NameFields names(*form, name);
    auto* grades = new QLineEdit(students_->item(selected, 3)->text());
    form->addRow("Оценки · 2 семестр", grades);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText("Сохранить");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            records_.editStudent(row, [&](const Student& student) {
                return student.group == groupName && text(student.fullName) == name;
            }, names.fullName(name), parseGrades(grades->text().toStdString()));
            dialog.accept();
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, "Запись не сохранена", QString::fromUtf8(error.what()));
        }
    });
    if (dialog.exec() == QDialog::Accepted) {
        refreshStudents();
        statusBar()->showMessage("Запись изменена.", 6000);
    }
}

void StudentWindow::deleteByName() {
    auto* nameItem = students_->item(students_->currentRow(), 1);
    if (!nameItem) {
        return;
    }
    const auto name = nameItem->text();
    const auto matches = [&](const Student& student) { return text(student.fullName) == name; };
    std::size_t count = 0;
    records_.source.visit([&](std::size_t, const Student& student) { count += matches(student); });
    const auto message = QString("Удалить все записи с Ф. И. О. «%1»?\nНайдено записей: %2.")
                             .arg(name).arg(count);
    QMessageBox dialog(QMessageBox::Question, "Удаление записей", message,
                       QMessageBox::NoButton, this);
    auto* cancel = dialog.addButton("Отмена", QMessageBox::RejectRole);
    auto* remove = dialog.addButton("Удалить", QMessageBox::DestructiveRole);
    dialog.setDefaultButton(cancel);
    dialog.exec();
    if (dialog.clickedButton() == remove) {
        const auto removed = records_.erase(matches);
        refreshStudents();
        statusBar()->showMessage(QString("Удалено записей: %1.").arg(removed), 6000);
    }
}
