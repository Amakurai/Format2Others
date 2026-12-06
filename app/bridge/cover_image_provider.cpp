#include "bridge/cover_image_provider.hpp"

#include <QColor>
#include <QLinearGradient>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>

#include "f2o/media/cover_extractor.hpp"

namespace f2o::ui {

namespace {

/// Pure geometric placeholder (no font/text rendering, 100% safe on Qt Quick pixmap worker threads).
QImage make_placeholder(const QSize& requested) {
    const int w = requested.width() > 0 ? requested.width() : 240;
    const int h = requested.height() > 0 ? requested.height() : 240;
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient grad(0, 0, w, h);
    grad.setColorAt(0.0, QColor(0xEE, 0xEA, 0xE2));
    grad.setColorAt(1.0, QColor(0xE1, 0xDC, 0xD2));
    p.fillRect(0, 0, w, h, grad);

    // Subtle concentric vinyl / waveform mark
    const qreal cx = w * 0.5;
    const qreal cy = h * 0.5;
    const qreal r = qMin(w, h) * 0.24;
    p.setPen(QPen(QColor(0xB5, 0xAE, 0xA2), qMax(2.0, r * 0.08)));
    p.drawEllipse(QPointF(cx, cy), r, r);
    p.setBrush(QColor(0xB5, 0xAE, 0xA2));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(cx, cy), r * 0.22, r * 0.22);
    return img;
}

}  // namespace

CoverImageProvider::CoverImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image),
      cache_(96) {}

QImage CoverImageProvider::requestImage(const QString& id,
                                        QSize* size,
                                        const QSize& requestedSize) {
    // Expected id format: <action>/<rev>/<tsMs>/<base64url_utf8_path>
    QString cleanId = id;
    while (cleanId.startsWith(QLatin1Char('/'))) {
        cleanId.remove(0, 1);
    }

    const QString cacheKey = cleanId + QStringLiteral("@") +
                             QString::number(requestedSize.width()) + QLatin1Char('x') +
                             QString::number(requestedSize.height());
    {
        QMutexLocker lock(&cache_mutex_);
        if (const QImage* cached = cache_.object(cacheKey)) {
            if (size != nullptr) *size = cached->size();
            return *cached;
        }
    }

    const QStringList parts = cleanId.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    QImage img;
    bool loadedRealImage = false;

    if (parts.size() >= 4) {
        const QString& action = parts[0];
        const double tsSec = static_cast<double>(parts[2].toLongLong()) / 1000.0;
        const QByteArray decoded =
            QByteArray::fromBase64(parts[3].toLatin1(), QByteArray::Base64UrlEncoding);
        const QString path = QString::fromUtf8(decoded);

        if (!path.isEmpty()) {
            const int maxDim = (requestedSize.isValid() && requestedSize.width() > 0)
                                   ? qBound(160, qMax(requestedSize.width(), requestedSize.height()) * 2, 720)
                                   : 640;
            if (action == QStringLiteral("frame")) {
                auto res = f2o::CoverExtractor::extract_video_frame(path.toStdString(), tsSec, maxDim);
                if (res && !res.value().data.empty()) {
                    loadedRealImage = img.loadFromData(
                        res.value().data.data(), static_cast<int>(res.value().data.size()));
                }
            } else if (action == QStringLiteral("embedded")) {
                auto res = f2o::CoverExtractor::extract_embedded_cover(path.toStdString());
                if (res && !res.value().data.empty()) {
                    loadedRealImage = img.loadFromData(
                        res.value().data.data(), static_cast<int>(res.value().data.size()));
                }
            } else if (action == QStringLiteral("file")) {
                loadedRealImage = img.load(path);
            }
        }
    }

    if (!loadedRealImage || img.isNull()) {
        img = make_placeholder(requestedSize);
    } else if (requestedSize.isValid() && requestedSize.width() > 0 && requestedSize.height() > 0) {
        img = img.scaled(requestedSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    }

    if (loadedRealImage && !img.isNull()) {
        QMutexLocker lock(&cache_mutex_);
        cache_.insert(cacheKey, new QImage(img));
    }

    if (size != nullptr) {
        *size = img.size();
    }
    return img;
}

}  // namespace f2o::ui
