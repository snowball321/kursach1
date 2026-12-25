#include "auth.hpp"
#include "binary_file.hpp"
#include "window.hpp"
#include "application.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QIcon>
#include <QPixmap>
#include <QLineEdit>
#ifdef Q_OS_UNIX
#include <QFile>
#include <sys/file.h>
#else
#include <QLockFile>
#endif
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QVBoxLayout>

#include <stdexcept>

namespace {
std::filesystem::path toPath(QString path) {
    return std::filesystem::u8path(path.toUtf8().constData());
}

QWidget* accountPage(QDialog& dialog, const std::filesystem::path& accountFile,
                     bool registering, QString& signedInUser) {
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    auto* login = new QLineEdit;
    login->setMaxLength(40);
    auto* password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    form->addRow("Логин", login);
    form->addRow("Пароль", password);
    QLineEdit* repeatPassword = nullptr;
    if (registering) {
        repeatPassword = new QLineEdit;
        repeatPassword->setEchoMode(QLineEdit::Password);
        form->addRow("Повторите пароль", repeatPassword);
        login->setPlaceholderText("Латинские буквы, цифры, ._-");
        password->setPlaceholderText("От 8 до 128 символов");
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* enter = buttons->button(QDialogButtonBox::Ok);
    enter->setText(registering ? "Создать и войти" : "Войти");
    enter->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
                     [=, &dialog, &signedInUser] {
        try {
            const auto user = login->text().trimmed();
            const auto secret = password->text();
            if (registering && secret != repeatPassword->text()) {
                throw std::invalid_argument("Пароли не совпадают.");
            }
            if (registering) {
                createAccount(accountFile, user.toStdString(), secret.toStdString());
            } else if (!authenticate(accountFile, user.toStdString(), secret.toStdString())) {
                password->clear();
                password->setFocus();
                throw std::invalid_argument("Неверный логин или пароль.");
            }
            signedInUser = user;
            dialog.accept();
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, registering ? "Регистрация не выполнена" : "Вход не выполнен",
                                 QString::fromUtf8(error.what()));
        }
    });
    return page;
}

QString signIn(const std::filesystem::path& accountFile) {
    QString signedInUser;
    QDialog dialog;
    dialog.setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                          Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    dialog.setWindowTitle("Зачётка · АВТФ НГТУ");
    dialog.setMinimumWidth(490);
    auto* outer = new QVBoxLayout(&dialog);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* panel = new QWidget;
    panel->setMaximumWidth(560);
    outer->addWidget(panel, 0, Qt::AlignCenter);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(22, 18, 22, 18);
    layout->setSpacing(14);
    auto* brand = new QLabel;
    brand->setAlignment(Qt::AlignCenter);
    brand->setPixmap(QPixmap(":/resources/avtf.png").scaledToHeight(46, Qt::SmoothTransformation));
    layout->addWidget(brand);
    auto* notice = new QLabel("У каждого преподавателя свой журнал на этом компьютере.");
    notice->setObjectName("secondary");
    notice->setAlignment(Qt::AlignCenter);
    layout->addWidget(notice);
    auto* tabs = new QTabWidget;
    tabs->addTab(accountPage(dialog, accountFile, false, signedInUser), "Войти");
    tabs->addTab(accountPage(dialog, accountFile, true, signedInUser), "Зарегистрироваться");
    layout->addWidget(tabs);
    const auto setDefaultButton = [tabs](int index) {
        auto* buttons = tabs->widget(index)->findChild<QDialogButtonBox*>();
        buttons->button(QDialogButtonBox::Ok)->setDefault(true);
    };
    QObject::connect(tabs, &QTabWidget::currentChanged, &dialog, setDefaultButton);
    tabs->setCurrentIndex(fileExists(accountFile) ? 0 : 1);
    setDefaultButton(tabs->currentIndex());
    // Окно входа должно сворачиваться независимо от других окон приложения.
    QEventLoop loop;
    QObject::connect(&dialog, &QDialog::finished, &loop, &QEventLoop::quit);
    dialog.show();
    loop.exec();
    return dialog.result() == QDialog::Accepted ? signedInUser : QString{};
}

void applyStyle(QApplication& app) {
    app.setStyle("Fusion");
    app.setStyleSheet(R"(
        QMainWindow, QDialog { background: #f3f6f6; }
        QLabel, QCheckBox { color: #132526; }
        QLabel#heading { font-size: 28px; font-weight: bold; }
        QLabel#secondary { color: #455d6c; }
        QLabel#summary {
            background: #e0f2ef; color: #18423d; border-radius: 8px;
            padding: 12px; font-weight: bold;
        }
        QTabWidget::pane { border: 1px solid #cdd9e0; background: #ffffff; }
        QTabBar::tab {
            color: #143a31; background: #e6efec; padding: 10px 14px;
            border: 1px solid #cdd9e0; border-bottom: none; margin-right: 3px;
        }
        QTabBar::tab:selected { background: #ffffff; color: #006c55; font-weight: bold; border-bottom: 3px solid #dc143f; }
        QLineEdit, QComboBox, QPushButton {
            background: #ffffff; color: #132526; padding: 7px 10px;
            border: 1px solid #bccbd5; border-radius: 5px;
        }
        QComboBox { padding-right: 22px; }
        QLineEdit:focus, QComboBox:focus, QPushButton:focus { border-color: #006c55; }
        QPushButton:hover { background: #eef6f6; }
        QPushButton[primary="true"] { background: #006c55; color: #ffffff; border-color: #006c55; }
        QPushButton[primary="true"]:hover { background: #005341; }
        QPushButton:disabled { background: #f0f3f5; color: #627784; }
        QTableWidget {
            background: #ffffff; alternate-background-color: #f3f8f6;
            color: #132526; border: 1px solid #cdd9e0; gridline-color: #dce6eb;
            selection-background-color: #d5eeeb; selection-color: #132526;
        }
        QHeaderView::section {
            background: #e6efec; color: #132526; padding: 7px;
            font-weight: bold; border: 0; border-right: 1px solid #d2dde5;
        }
        QStatusBar { color: #455d6c; }
    )");
}
} // namespace

int runApplication(QApplication& app) {
    app.setApplicationName("Zachetka");
    app.setWindowIcon(QIcon(":/resources/faculty.png"));
    applyStyle(app);
    QCommandLineParser parser;
    parser.setApplicationDescription("Многофакторный анализ успеваемости студентов ИБ");
    parser.addHelpOption();
    const QCommandLineOption customDirectory("data-dir", "Каталог бинарных файлов.", "path");
    parser.addOption(customDirectory);
    parser.process(app);

    try {
        const QString directory = parser.isSet(customDirectory)
            ? QFileInfo(parser.value(customDirectory)).absoluteFilePath()
            : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (directory.isEmpty() || !QDir().mkpath(directory)) {
            throw std::runtime_error("Не удалось открыть каталог данных.");
        }
        const auto path = toPath(directory);
        const auto lockPath = QDir(directory).filePath("session.lock");
#ifdef Q_OS_UNIX
        // Блокировка на файле тома освобождается ядром даже при остановке контейнера.
        QFile lock(lockPath);
        const bool locked = lock.open(QIODevice::ReadWrite) && flock(lock.handle(), LOCK_EX | LOCK_NB) == 0;
#else
        QLockFile lock(lockPath);
        const bool locked = lock.tryLock();
#endif
        if (!locked) {
            throw std::runtime_error("Каталог данных уже открыт или недоступен для записи.");
        }
        for (;;) {
            app.setQuitOnLastWindowClosed(false);
            const auto login = signIn(path / "account.bin");
            if (login.isEmpty()) return 0;

            const auto profile = profileDirectory(path, login.toStdString());
            StudentWindow window(profile, login);
            window.show();
            app.setQuitOnLastWindowClosed(true);
            const int result = app.exec();
            if (!window.logoutRequested() || result != 0) return result;
        }
    } catch (const std::exception& error) {
        QMessageBox::critical(nullptr, "Не удалось запустить программу", QString::fromUtf8(error.what()));
        return 1;
    }
}
