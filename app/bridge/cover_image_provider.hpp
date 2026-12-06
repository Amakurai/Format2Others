#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>

namespace f2o::ui {

/// Thread-safe, memory-cached QQuickImageProvider serving zero-disk-temp video frame
/// thumbnails, embedded audio covers, and external cover images to QML Image elements.
class CoverImageProvider : public QQuickImageProvider {
public:
    CoverImageProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

private:
    QMutex cache_mutex_;
    QCache<QString, QImage> cache_;
};

}  // namespace f2o::ui
