#pragma once

#include <QQuickImageProvider>

namespace f2o::ui {

/// Serves zero-disk-temp video frame thumbnails, embedded audio covers, and external
/// cover images directly to QML Image elements via `image://cover/...`.
class CoverImageProvider : public QQuickImageProvider {
public:
    CoverImageProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
};

}  // namespace f2o::ui
