#include "bridge/task_list_model.hpp"

#include <QFileInfo>
#include <cmath>

namespace f2o::ui {

namespace {

QString ui_state_key(UiItemState s) {
    switch (s) {
        case UiItemState::Ready: return QStringLiteral("ready");
        case UiItemState::Queued: return QStringLiteral("queued");
        case UiItemState::Planning: return QStringLiteral("planning");
        case UiItemState::Running: return QStringLiteral("running");
        case UiItemState::Completed: return QStringLiteral("completed");
        case UiItemState::Failed: return QStringLiteral("failed");
        case UiItemState::Canceled: return QStringLiteral("canceled");
    }
    return QStringLiteral("ready");
}

QString ui_state_label(UiItemState s) {
    switch (s) {
        case UiItemState::Ready: return QStringLiteral("待转换");
        case UiItemState::Queued: return QStringLiteral("排队中");
        case UiItemState::Planning: return QStringLiteral("分析中");
        case UiItemState::Running: return QStringLiteral("转换中");
        case UiItemState::Completed: return QStringLiteral("已完成");
        case UiItemState::Failed: return QStringLiteral("失败");
        case UiItemState::Canceled: return QStringLiteral("已取消");
    }
    return QStringLiteral("待转换");
}

QString build_media_summary(const f2o::MediaInfo& m) {
    QStringList parts;
    if (m.has_video()) {
        parts << QStringLiteral("%1×%2 %3")
                     .arg(m.video->width)
                     .arg(m.video->height)
                     .arg(QString::fromStdString(m.video->codec_name).toUpper());
    }
    if (m.has_audio()) {
        const double khz = static_cast<double>(m.audio->sample_rate) / 1000.0;
        parts << QStringLiteral("%1 %2kHz %3ch")
                     .arg(QString::fromStdString(m.audio->codec_name).toUpper())
                     .arg(QString::number(khz, 'f', 1))
                     .arg(m.audio->channels);
    }
    if (m.duration_sec > 0.0) {
        parts << TaskListModel::formatDuration(m.duration_sec);
    }
    return parts.join(QStringLiteral(" · "));
}

}  // namespace

TaskListModel::TaskListModel(QObject* parent) : QAbstractListModel(parent) {}

int TaskListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return items_.size();
}

QVariant TaskListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= items_.size()) {
        return {};
    }
    const auto& it = items_[index.row()];
    switch (role) {
        case UiIdRole:
            return static_cast<qulonglong>(it.ui_id);
        case FileNameRole:
            return QString::fromStdString(it.input_path.filename().string());
        case InputPathRole:
            return QString::fromStdString(it.input_path.string());
        case OutputPathRole:
            return QString::fromStdString(it.output_path.string());
        case MediaSummaryRole:
            return build_media_summary(it.media);
        case DurationSecRole:
            return it.media.duration_sec;
        case HasVideoRole:
            return it.media.has_video();
        case HasAudioRole:
            return it.media.has_audio();
        case HasEmbeddedCoverRole:
            return it.media.has_attached_cover;
        case InputSizeTextRole:
            return formatBytes(it.media.file_size_bytes);
        case ModeRole:
            return static_cast<int>(it.options.mode);
        case TargetContainerRole:
            return QString::fromStdString(it.options.target_container).toUpper();
        case PlanSummaryRole:
            if (it.plan.has_value()) {
                return QString::fromStdString(it.plan->summary);
            }
            return QString::fromStdString(it.plan_error);
        case IsRemuxRole:
            return it.plan.has_value() && it.plan->is_pure_remux;
        case PlanValidRole:
            return it.plan.has_value();
        case StateRole:
            return ui_state_key(it.state);
        case StateLabelRole:
            return ui_state_label(it.state);
        case ProgressRole:
            return it.progress.percent;
        case SpeedTextRole:
            return it.progress.speed_x > 0.05
                       ? QStringLiteral("%1x").arg(QString::number(it.progress.speed_x, 'f', 1))
                       : QString();
        case EtaTextRole:
            return it.progress.eta_sec >= 0.5 ? formatDuration(it.progress.eta_sec) : QString();
        case PassTextRole:
            return it.progress.total_passes > 1
                       ? QStringLiteral("Pass %1/%2")
                             .arg(it.progress.current_pass)
                             .arg(it.progress.total_passes)
                       : QString();
        case OutputSizeTextRole:
            if (it.stats.has_value()) {
                return formatBytes(it.stats->output_bytes);
            }
            if (it.progress.output_bytes > 0) {
                return formatBytes(it.progress.output_bytes);
            }
            return QString();
        case CompressionTextRole:
            if (it.stats.has_value() && it.stats->input_bytes > 0) {
                if (it.stats->was_remux && it.options.mode == f2o::ConvertMode::VideoToVideo) {
                    return QStringLiteral("无损直通 · %1s")
                        .arg(QString::number(it.stats->elapsed_sec, 'f', 2));
                }
                const double diff_pct =
                    ((static_cast<double>(it.stats->output_bytes) -
                      static_cast<double>(it.stats->input_bytes)) /
                     static_cast<double>(it.stats->input_bytes)) *
                    100.0;
                const QString sign = diff_pct > 0.0 ? QStringLiteral("+") : QString();
                return QStringLiteral("%1%2% · %3s")
                    .arg(sign)
                    .arg(QString::number(diff_pct, 'f', 0))
                    .arg(QString::number(it.stats->elapsed_sec, 'f', 2));
            }
            return QString();
        case ErrorMessageRole:
            return QString::fromStdString(it.error_message.empty() ? it.plan_error : it.error_message);
        case WasRemuxRole:
            return it.stats.has_value() && it.stats->was_remux;
        default:
            return {};
    }
}

QHash<int, QByteArray> TaskListModel::roleNames() const {
    return {
        {UiIdRole, "uiId"},
        {FileNameRole, "fileName"},
        {InputPathRole, "inputPath"},
        {OutputPathRole, "outputPath"},
        {MediaSummaryRole, "mediaSummary"},
        {DurationSecRole, "durationSec"},
        {HasVideoRole, "hasVideo"},
        {HasAudioRole, "hasAudio"},
        {HasEmbeddedCoverRole, "hasEmbeddedCover"},
        {InputSizeTextRole, "inputSizeText"},
        {ModeRole, "convertMode"},
        {TargetContainerRole, "targetContainer"},
        {PlanSummaryRole, "planSummary"},
        {IsRemuxRole, "isRemux"},
        {PlanValidRole, "planValid"},
        {StateRole, "taskState"},
        {StateLabelRole, "stateLabel"},
        {ProgressRole, "progress"},
        {SpeedTextRole, "speedText"},
        {EtaTextRole, "etaText"},
        {PassTextRole, "passText"},
        {OutputSizeTextRole, "outputSizeText"},
        {CompressionTextRole, "compressionText"},
        {ErrorMessageRole, "errorMessage"},
        {WasRemuxRole, "wasRemux"},
    };
}

int TaskListModel::appendItem(UiTaskItem item) {
    const int row = items_.size();
    beginInsertRows(QModelIndex(), row, row);
    items_.push_back(std::move(item));
    endInsertRows();
    return row;
}

bool TaskListModel::removeRowAt(int row) {
    if (row < 0 || row >= items_.size()) return false;
    beginRemoveRows(QModelIndex(), row, row);
    items_.removeAt(row);
    endRemoveRows();
    return true;
}

void TaskListModel::clearAll() {
    if (items_.isEmpty()) return;
    beginResetModel();
    items_.clear();
    endResetModel();
}

void TaskListModel::clearCompleted() {
    for (int i = items_.size() - 1; i >= 0; --i) {
        if (items_[i].state == UiItemState::Completed ||
            items_[i].state == UiItemState::Canceled) {
            removeRowAt(i);
        }
    }
}

UiTaskItem* TaskListModel::itemAt(int row) {
    if (row < 0 || row >= items_.size()) return nullptr;
    return &items_[row];
}

const UiTaskItem* TaskListModel::itemAt(int row) const {
    if (row < 0 || row >= items_.size()) return nullptr;
    return &items_[row];
}

int TaskListModel::findRowBySchedulerId(std::uint64_t scheduler_id) const {
    if (scheduler_id == 0) return -1;
    for (int i = 0; i < items_.size(); ++i) {
        if (items_[i].scheduler_id == scheduler_id) return i;
    }
    return -1;
}

int TaskListModel::findRowByUiId(std::uint64_t ui_id) const {
    for (int i = 0; i < items_.size(); ++i) {
        if (items_[i].ui_id == ui_id) return i;
    }
    return -1;
}

void TaskListModel::notifyRowChanged(int row, const QVector<int>& roles) {
    if (row < 0 || row >= items_.size()) return;
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, roles);
}

QString TaskListModel::formatBytes(std::uint64_t bytes) {
    constexpr double kKB = 1024.0;
    constexpr double kMB = kKB * 1024.0;
    constexpr double kGB = kMB * 1024.0;
    const auto b = static_cast<double>(bytes);
    if (b >= kGB) return QStringLiteral("%1 GB").arg(QString::number(b / kGB, 'f', 2));
    if (b >= kMB) return QStringLiteral("%1 MB").arg(QString::number(b / kMB, 'f', 2));
    if (b >= kKB) return QStringLiteral("%1 KB").arg(QString::number(b / kKB, 'f', 1));
    return QStringLiteral("%1 B").arg(bytes);
}

QString TaskListModel::formatDuration(double seconds) {
    if (seconds < 0.0 || !std::isfinite(seconds)) return QStringLiteral("00:00");
    const auto total = static_cast<int>(std::lround(seconds));
    const int hrs = total / 3600;
    const int mins = (total % 3600) / 60;
    const int secs = total % 60;
    if (hrs > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hrs, 2, 10, QChar('0'))
            .arg(mins, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(mins, 2, 10, QChar('0'))
        .arg(secs, 2, 10, QChar('0'));
}

}  // namespace f2o::ui
