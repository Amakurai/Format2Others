#include "bridge/cover_image_provider.hpp"

#include <QColor>
#include <QPainter>
#include <QUrl>
#include <QUrlQuery>

#include "f2o/media/cover_extractor.hpp"

namespace f2o::ui {

namespace {

QImage make_placeholder(const QSize& requested) {
    const int w = requested.width() > 0 ? requested.width() : 320;
    const int h = requested.height() > 0 ? requested.height() : 180;
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(QColor(0x1E, 0x24, 0x33));
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QColor(0x64, 0x74, 0x8B));
    p.drawRect(1, 1, w - 2, h - 2);
    p.drawText(img.rect(), Qt::AlignCenter, QStringLiteral("No Cover Preview"));
    return img;
}

}  // namespace

CoverImageProvider::CoverImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage CoverImageProvider::requestImage(const QString& id,
                                        QSize* size,
                                        const QSize& requestedSize) {
    // Expected id format: <action>/<rev>/<tsMs>/<base64url_utf8_path>
    QString cleanId = id;
    while (cleanId.startsWith(QLatin1Char('/'))) {
        cleanId.remove(0, 1);
    }
    const QStringList parts = cleanId.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    QImage img;

    if (parts.size() >= 4) {
        const QString& action = parts[0];
        const double tsSec = static_cast<double>(parts[2].toLongLong()) / 1000.0;
        const QByteArray decoded =
            QByteArray::fromBase64(parts[3].toLatin1(), QByteArray::Base64UrlEncoding);
        const QString path = QString::fromUtf8(decoded);

        if (!path.isEmpty()) {
            if (action == QStringLiteral("frame")) {
                auto res = f2o::CoverExtractor::extract_video_frame(path.toStdString(), tsSec, 640);
                if (res && !res.value().data.empty()) {
                    img.loadFromData(res.value().data.data(),
                                     static_cast<int>(res.value().data.size()));
                }
            } else if (action == QStringLiteral("embedded")) {
                auto res = f2o::CoverExtractor::extract_embedded_cover(path.toStdString());
                if (res && !res.value().data.empty()) {
                    img.loadFromData(res.value().data.data(),
                                     static_cast<int>(res.value().data.size()));
                }
            } else if (action == QStringLiteral("file")) {
                img.load(path);
            }
        }
    }

    if (img.isNull()) {
        img = make_placeholder(requestedSize);
    } else if (requestedSize.isValid() && requestedSize.width() > 0 && requestedSize.height() > 0) {
        img = img.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    if (size != nullptr) {
        *size = img.size();
    }
    return img;
}

}  // namespace f2o::ui
