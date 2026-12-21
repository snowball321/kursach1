#include "application.hpp"
#include "window.hpp"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>

namespace {
int step = 0;

void check(bool ok) {
    if (!ok) qFatal("Ошибка проверки окна, шаг %d", step);
}

void click(QWidget* widget, const QString& name) {
    for (auto* b : widget->findChildren<QPushButton*>()) {
        if (b->text() == name && b->isVisible()) {
            b->click();
            return;
        }
    }
    qFatal("Нет кнопки на шаге %d", step);
}

void next() {
    auto* dialog = dynamic_cast<QDialog*>(QApplication::activeModalWidget());
    StudentWindow* window = nullptr;
    for (auto* w : QApplication::topLevelWidgets()) {
        if (auto* student = dynamic_cast<StudentWindow*>(w); student && student->isVisible()) {
            window = student;
        }
    }
    if (dialog) {
        if (step == 0 || step == 2 || step == 4 || step == 6) {
            auto* tabs = dialog->findChild<QTabWidget*>();
            check(tabs && !QApplication::windowIcon().isNull());
            if (step == 6) {
                ++step;
                dialog->reject();
                return;
            }
            tabs->setCurrentIndex(step == 4 ? 0 : 1);
            auto* page = tabs->currentWidget();
            const auto fields = page->findChildren<QLineEdit*>();
            check(fields.size() == (step == 4 ? 2 : 3));
            for (auto* field : fields) check(field->text().isEmpty());
            fields[0]->setText(step == 2 ? "second" : "first");
            fields[1]->setText("test-password");
            if (step != 4) fields[2]->setText("test-password");
            page->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
        } else {
            qFatal("Лишнее окно на шаге %d", step);
        }
    } else if (window) {
        auto* table = window->findChild<QTabWidget*>()->widget(0)->findChild<QTableWidget*>();
        check(table && table->rowCount() == (step == 5 ? 1 : 0));
        if (step == 1) {
            QTimer::singleShot(60, [] {
                auto* modal = QApplication::activeModalWidget();
                check(modal);
                const auto fields = modal->findChildren<QLineEdit*>();
                const QStringList values{"Смирнова", "Анна", "", "АБ520", "5 4", "5"};
                check(fields.size() == values.size());
                for (int i = 0; i < fields.size(); ++i) fields[i]->setText(values[i]);
                click(modal, "Сохранить");
            });
            click(window, "Добавить студента");
        }
        if (step == 1 || step == 5) {
            check(table->rowCount() == 1 && table->item(0, 1)->text() == "Смирнова Анна");
            QTimer::singleShot(70, [] {
                auto* modal = QApplication::activeModalWidget();
                check(modal);
                auto* link = modal->findChild<QLineEdit*>();
                if (step == 1) {
                    check(link->text() == "https://disk.yandex.ru/d/FxYx9x-4CHZAEA");
                    link->setText("https://disk.yandex.ru/d/test");
                    click(modal, "Сохранить");
                }
                check(link->text() == "https://disk.yandex.ru/d/test");
                bool found = false;
                for (auto* label : modal->findChildren<QLabel*>()) {
                    if (!label->pixmap(Qt::ReturnByValue).isNull()) found = true;
                }
                check(found);
                click(modal, "Закрыть");
            });
            click(window, "QR-код");
        }
        click(window, "Выйти");
    } else {
        QTimer::singleShot(50, qApp, next);
        return;
    }
    ++step;
    QTimer::singleShot(80, qApp, next);
}
} // namespace

int main() {
    QTemporaryDir tmp;
    check(tmp.isValid());
    int argc = 3;
    char name[] = "window_tests";
    char mode[] = "--data-dir";
    auto path = tmp.path().toUtf8();
    char* argv[] = {name, mode, path.data(), nullptr};
    QApplication app(argc, argv);
    QTimer::singleShot(100, &app, next);
    const int result = runApplication(app);
    check(step == 7);
    return result;
}
