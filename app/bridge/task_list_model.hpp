#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVector>
#include <cstdint>
#include <filesystem>
#include <optional>

#include "f2o/model/media_types.hpp"

namespace f2o::ui {

enum class UiItemState : std::uint8_t {
    Ready = 0,
    Queued,
    Planning,
    Running,
    Completed,
    Failed,
    Canceled
};

struct UiTaskItem {
    std::uint64_t ui_id = 0;
    std::uint64_t scheduler_id = 0;
    std::filesystem::path input_path;
    std::filesystem::path output_path;
    f2o::MediaInfo media;
    f2o::TranscodeOptions options;
    std::optional<f2o::ExecutionPlan> plan;
    std::string plan_error;
    UiItemState state = UiItemState::Ready;
    f2o::ProgressInfo progress;
    std::optional<f2o::ConversionStats> stats;
    std::string error_message;
};

class TaskListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        UiIdRole = Qt::UserRole + 1,
        FileNameRole,
        InputPathRole,
        OutputPathRole,
        OutputFileNameRole,
        MediaSummaryRole,
        DurationSecRole,
        DurationTextRole,
        HasVideoRole,
        HasAudioRole,
        HasEmbeddedCoverRole,
        ThumbnailUrlRole,
        InputSizeTextRole,
        EstimatedSizeTextRole,
        ModeRole,
        TargetContainerRole,
        PlanSummaryRole,
        RemuxReasonRole,
        CanRestoreRemuxRole,
        IsRemuxRole,
        PlanValidRole,
        StateRole,
        StateLabelRole,
        ProgressRole,
        SpeedTextRole,
        EtaTextRole,
        PassTextRole,
        OutputSizeTextRole,
        CompressionTextRole,
        ErrorMessageRole,
        WasRemuxRole
    };

    explicit TaskListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int appendItem(UiTaskItem item);
    bool removeRowAt(int row);
    void clearAll();
    void clearCompleted();

    [[nodiscard]] int count() const noexcept { return items_.size(); }
    [[nodiscard]] UiTaskItem* itemAt(int row);
    [[nodiscard]] const UiTaskItem* itemAt(int row) const;
    [[nodiscard]] int findRowBySchedulerId(std::uint64_t scheduler_id) const;
    [[nodiscard]] int findRowByUiId(std::uint64_t ui_id) const;

    void notifyRowChanged(int row, const QVector<int>& roles = {});

    [[nodiscard]] static QString formatBytes(std::uint64_t bytes);
    [[nodiscard]] static QString formatDuration(double seconds);
    [[nodiscard]] static QString encodePathBase64Url(const std::filesystem::path& p);

private:
    QVector<UiTaskItem> items_;
};

}  // namespace f2o::ui
