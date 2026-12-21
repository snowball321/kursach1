#include "share.hpp"

#include <QDialog>
#include <QFile>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSaveFile>
#include <QUrl>
#include <QVBoxLayout>
#include <memory>
#include <qrencode.h>

namespace {
QPixmap makeCode(const QByteArray& url) {
    std::unique_ptr<QRcode, decltype(&QRcode_free)> code(
        QRcode_encodeString8bit(url.constData(), 0, QR_ECLEVEL_M), QRcode_free);
    if (!code) return {};

    // Белая рамка в четыре модуля нужна для распознавания камерой.
    const int side = code->width + 8;
    QImage image(side, side, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 0; y < code->width; ++y) {
        for (int x = 0; x < code->width; ++x) {
            if (code->data[y * code->width + x] & 1) image.setPixel(x + 4, y + 4, qRgb(0, 0, 0));
        }
    }
    return QPixmap::fromImage(image.scaledToWidth((360 / side) * side, Qt::FastTransformation));
}
} // namespace

void showDownloadCode(QWidget* parent, const std::filesystem::path& profile) {
    const auto path = QString::fromStdString((profile / "download.txt").u8string());
    QDialog dialog(parent);
    dialog.setWindowTitle("QR-код для скачивания программы");
    dialog.setMinimumWidth(450);
    auto* box = new QVBoxLayout(&dialog);
    box->setContentsMargins(22, 18, 22, 18);
    box->setSpacing(12);
    auto* code = new QLabel;
    code->setAlignment(Qt::AlignCenter);
    box->addWidget(code);
    auto* label = new QLabel("Публичная ссылка на папку с программой");
    box->addWidget(label);
    auto* link = new QLineEdit;
    link->setPlaceholderText("Вставьте ссылку с Яндекс Диска");
    link->setMaxLength(1024);
    box->addWidget(link);
    auto* hint = new QLabel;
    hint->setObjectName("secondary");
    hint->setWordWrap(true);
    box->addWidget(hint);
    auto* buttons = new QHBoxLayout;
    auto* save = new QPushButton("Сохранить");
    save->setProperty("primary", true);
    save->setDefault(true);
    auto* close = new QPushButton("Закрыть");
    buttons->addStretch();
    buttons->addWidget(close);
    buttons->addWidget(save);
    box->addLayout(buttons);

    const auto update = [=](bool write) {
        const auto input = link->text().trimmed();
        const QUrl url(input, QUrl::StrictMode);
        code->hide();
        if (input.isEmpty()) {
            hint->setText("Добавьте ссылку с доступом на просмотр. Публикуйте только файлы программы.");
            return;
        }
        if (!url.isValid() || url.scheme() != "https" || url.host().isEmpty() || !url.userInfo().isEmpty()) {
            hint->setText("Введите полную ссылку, начинающуюся с https://");
            return;
        }
        const auto data = url.toEncoded();
        const auto pixmap = makeCode(data);
        if (pixmap.isNull() || data.size() > 1024) {
            hint->setText("Ссылка слишком длинная. Используйте короткую ссылку на папку.");
            return;
        }
        if (write) {
            QSaveFile file(path);
            if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
                hint->setText("Не удалось сохранить ссылку.");
                return;
            }
        }
        code->setPixmap(pixmap);
        code->show();
        hint->setText("Наведите камеру телефона на код, чтобы открыть папку с программой.");
        save->setEnabled(false);
    };
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        link->setText(QString::fromUtf8(file.read(1024)));
        file.close();
    } else {
        link->setText("https://disk.yandex.ru/d/FxYx9x-4CHZAEA");
    }
    update(false);
    QObject::connect(link, &QLineEdit::textChanged, &dialog, [=] {
        code->hide();
        save->setEnabled(true);
        hint->setText("Сохраните ссылку, чтобы обновить QR-код.");
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [=] { update(true); });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}
