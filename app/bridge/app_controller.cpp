#include "bridge/app_controller.hpp"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QUrlQuery>
#include <algorithm>
#include <set>
#include <thread>

#include "f2o/media/cover_extractor.hpp"
#include "f2o/model/presets.hpp"
#include "f2o/planner/smart_planner.hpp"
#include "f2o/platform/path_provider.hpp"
#include "f2o/probe/media_prober.hpp"

namespace f2o::ui {

namespace {

bool is_supported_media_extension(const std::filesystem::path& p) {
    static const std::set<std::string> exts = {
        ".mp4", ".mkv", ".mov", ".webm", ".avi", ".flv", ".ts", ".m4v", ".wmv", ".mpg", ".mpeg",
        ".mp3", ".flac", ".wav", ".aac", ".m4a", ".ogg", ".opus", ".alac", ".ape", ".wma", ".aiff"};
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return exts.contains(ext);
}

UiItemState map_scheduler_state(f2o::TaskState st) {
    switch (st) {
        case f2o::TaskState::Queued: return UiItemState::Queued;
        case f2o::TaskState::Planning: return UiItemState::Planning;
        case f2o::TaskState::Running: return UiItemState::Running;
        case f2o::TaskState::Completed: return UiItemState::Completed;
        case f2o::TaskState::Failed: return UiItemState::Failed;
        case f2o::TaskState::Canceled: return UiItemState::Canceled;
    }
    return UiItemState::Ready;
}

}  // namespace

AppController::AppController(QObject* parent)
    : QObject(parent),
      scheduler_(2),
      output_dir_(f2o::PathProvider::default_output_directory()) {
    f2o::SchedulerCallbacks cbs;
    cbs.on_task_updated = [this](const f2o::TaskSnapshot& snap) {
        QMetaObject::invokeMethod(
            this, [this, snap]() { onSchedulerTaskUpdated(snap); }, Qt::QueuedConnection);
    };
    cbs.on_task_progress = [this](std::uint64_t id, const f2o::ProgressInfo& prog) {
        QMetaObject::invokeMethod(
            this, [this, id, prog]() { onSchedulerTaskProgress(id, prog); }, Qt::QueuedConnection);
    };
    scheduler_.set_callbacks(std::move(cbs));

    const auto& caps = f2o::CodecCapabilityDetector::detect();
    int hw_count = 0;
    for (const auto& v : caps.video_encoders) {
        if (v.is_hardware) ++hw_count;
    }
    setStatusBanner(QStringLiteral("FFmpeg 6.1 原生引擎就绪 · 已探测 %1 个视频编码器（%2 个硬件加速）与 %3 个音频编码器")
                        .arg(caps.video_encoders.size())
                        .arg(hw_count)
                        .arg(caps.audio_encoders.size()));
}

AppController::~AppController() {
    scheduler_.set_callbacks({});
    scheduler_.cancel_all();
}

void AppController::setSelectedIndex(int idx) {
    if (idx < -1 || idx >= model_.count()) {
        idx = model_.count() > 0 ? 0 : -1;
    }
    if (selected_index_ == idx) return;
    selected_index_ = idx;
    if (const auto* item = model_.itemAt(selected_index_)) {
        const int item_mode = static_cast<int>(item->options.mode);
        if (current_mode_ != item_mode) {
            current_mode_ = item_mode;
            emit currentModeChanged();
        }
    }
    emit selectedTaskChanged();
}

void AppController::selectAdjacentTask(int delta) {
    if (model_.count() == 0) return;
    const int base = selected_index_ < 0 ? 0 : selected_index_;
    setSelectedIndex(std::clamp(base + delta, 0, model_.count() - 1));
}

void AppController::setCurrentMode(int mode) {
    mode = std::clamp(mode, 0, 2);
    if (current_mode_ != mode) {
        current_mode_ = mode;
        emit currentModeChanged();
    }
    if (auto* item = model_.itemAt(selected_index_)) {
        if (item->state == UiItemState::Ready || item->state == UiItemState::Failed ||
            item->state == UiItemState::Canceled) {
            const auto target_mode = static_cast<f2o::ConvertMode>(mode);
            if (item->options.mode != target_mode) {
                item->options.mode = target_mode;
                if (target_mode == f2o::ConvertMode::VideoToVideo) {
                    item->options.target_container = "mp4";
                    item->options.video_encoder = "auto";
                    item->options.audio_encoder = "auto";
                    item->options.smart_remux = true;
                } else if (target_mode == f2o::ConvertMode::VideoToAudio) {
                    item->options.target_container = "m4a";
                    item->options.audio_encoder = "auto";
                    item->options.smart_remux = true;
                    item->options.cover_mode = f2o::CoverMode::ExtractVideoFrame;
                } else {
                    item->options.target_container = "mp3";
                    item->options.audio_encoder = "auto";
                    item->options.smart_remux = true;
                    item->options.cover_mode = f2o::CoverMode::KeepOriginal;
                }
                replanRow(selected_index_);
                emit countsChanged();
                emit selectedTaskChanged();
            }
        }
    }
}

QVariantMap AppController::selectedTask() const {
    QVariantMap m;
    const auto* item = model_.itemAt(selected_index_);
    if (!item) {
        m[QStringLiteral("valid")] = false;
        return m;
    }

    m[QStringLiteral("valid")] = true;
    m[QStringLiteral("index")] = selected_index_;
    m[QStringLiteral("uiId")] = static_cast<qulonglong>(item->ui_id);
    m[QStringLiteral("fileName")] = QString::fromStdString(item->input_path.filename().string());
    m[QStringLiteral("inputPath")] = QString::fromStdString(item->input_path.string());
    m[QStringLiteral("outputPath")] = QString::fromStdString(item->output_path.string());
    m[QStringLiteral("outputFileName")] = QString::fromStdString(item->output_path.filename().string());
    m[QStringLiteral("outputDirDisplay")] =
        QString::fromStdString(item->output_path.parent_path().string());
    m[QStringLiteral("durationSec")] = item->media.duration_sec;
    m[QStringLiteral("durationText")] = TaskListModel::formatDuration(item->media.duration_sec);
    m[QStringLiteral("inputSizeText")] = TaskListModel::formatBytes(item->media.file_size_bytes);
    m[QStringLiteral("hasVideo")] = item->media.has_video();
    m[QStringLiteral("hasAudio")] = item->media.has_audio();
    m[QStringLiteral("hasEmbeddedCover")] = item->media.has_attached_cover;
    m[QStringLiteral("srcWidth")] = item->media.has_video() ? item->media.video->width : 0;
    m[QStringLiteral("srcHeight")] = item->media.has_video() ? item->media.video->height : 0;
    m[QStringLiteral("srcFps")] = item->media.has_video() ? item->media.video->fps : 0.0;
    m[QStringLiteral("srcVideoCodec")] =
        item->media.has_video() ? QString::fromStdString(item->media.video->codec_name).toUpper()
                                : QString();
    m[QStringLiteral("srcAudioCodec")] =
        item->media.has_audio() ? QString::fromStdString(item->media.audio->codec_name).toUpper()
                                : QString();
    m[QStringLiteral("editable")] =
        (item->state == UiItemState::Ready || item->state == UiItemState::Failed ||
         item->state == UiItemState::Canceled);

    // Options
    const auto& o = item->options;
    m[QStringLiteral("mode")] = static_cast<int>(o.mode);
    m[QStringLiteral("targetContainer")] = QString::fromStdString(o.target_container);
    m[QStringLiteral("smartRemux")] = o.smart_remux;
    m[QStringLiteral("videoEncoder")] = QString::fromStdString(o.video_encoder);
    m[QStringLiteral("preferHardware")] = o.prefer_hardware;
    m[QStringLiteral("width")] = o.width;
    m[QStringLiteral("height")] = o.height;
    m[QStringLiteral("fps")] = o.fps;
    m[QStringLiteral("qualityMode")] = static_cast<int>(o.quality_mode);
    m[QStringLiteral("crf")] = o.crf;
    m[QStringLiteral("videoBitrateKbps")] = static_cast<int>(o.video_bitrate_bps / 1000);
    m[QStringLiteral("encoderPreset")] = QString::fromStdString(o.encoder_preset);
    m[QStringLiteral("targetSizeMb")] =
        static_cast<double>(o.target_size_bytes) / (1024.0 * 1024.0);
    m[QStringLiteral("twoPass")] = o.two_pass;
    m[QStringLiteral("stripAudio")] = o.strip_audio;
    m[QStringLiteral("audioEncoder")] = QString::fromStdString(o.audio_encoder);
    m[QStringLiteral("sampleRate")] = o.sample_rate;
    m[QStringLiteral("channels")] = o.channels;
    m[QStringLiteral("audioBitrateKbps")] = static_cast<int>(o.audio_bitrate_bps / 1000);
    m[QStringLiteral("normalizeLoudness")] = o.normalize_loudness;
    m[QStringLiteral("targetLufs")] = o.target_lufs;
    m[QStringLiteral("trimEnabled")] = o.start_sec.has_value() || o.end_sec.has_value();
    m[QStringLiteral("startSec")] = o.start_sec.value_or(0.0);
    m[QStringLiteral("endSec")] = o.end_sec.value_or(item->media.duration_sec);
    m[QStringLiteral("preserveMetadata")] = o.preserve_metadata;
    m[QStringLiteral("coverMode")] = static_cast<int>(o.cover_mode);
    m[QStringLiteral("coverFrameTimeSec")] =
        o.cover_frame_time_sec >= 0.0 ? o.cover_frame_time_sec
                                      : (item->media.duration_sec * 0.15);
    m[QStringLiteral("externalCoverPath")] = QString::fromStdString(o.external_cover_path.string());

    // Effective metadata preview
    const auto merged = f2o::MetadataHelper::merge_metadata(item->media, o);
    auto meta_val = [&](const std::string& key) {
        auto it = merged.find(key);
        return it != merged.end() ? QString::fromStdString(it->second) : QString();
    };
    m[QStringLiteral("metaTitle")] = meta_val("title");
    m[QStringLiteral("metaArtist")] = meta_val("artist");
    m[QStringLiteral("metaAlbum")] = meta_val("album");
    m[QStringLiteral("metaDate")] = meta_val("date");
    m[QStringLiteral("metaGenre")] = meta_val("genre");
    m[QStringLiteral("metaTrack")] = meta_val("track");
    m[QStringLiteral("metaComment")] = meta_val("comment");

    // Live SmartPlanner result & UX explanations
    m[QStringLiteral("planValid")] = item->plan.has_value();
    m[QStringLiteral("isRemux")] = item->plan.has_value() && item->plan->is_pure_remux;
    m[QStringLiteral("canRestoreRemux")] = item->plan.has_value() && item->plan->can_restore_remux;
    m[QStringLiteral("remuxReason")] =
        item->plan.has_value() ? QString::fromStdString(item->plan->remux_reason) : QString();
    m[QStringLiteral("estimatedSizeText")] =
        (item->plan.has_value() && item->plan->estimated_output_bytes > 0)
            ? (QStringLiteral("约 ") + TaskListModel::formatBytes(item->plan->estimated_output_bytes))
            : QString();
    m[QStringLiteral("planSummary")] =
        item->plan.has_value() ? QString::fromStdString(item->plan->summary)
                               : QString::fromStdString(item->plan_error);
    m[QStringLiteral("plannedVideoBitrateKbps")] =
        item->plan.has_value() ? static_cast<int>(item->plan->planned_video_bitrate_bps / 1000) : 0;
    m[QStringLiteral("plannedAudioBitrateKbps")] =
        item->plan.has_value() ? static_cast<int>(item->plan->planned_audio_bitrate_bps / 1000) : 0;
    QStringList warns;
    if (item->plan.has_value()) {
        for (const auto& w : item->plan->warnings) {
            warns << QString::fromStdString(w);
        }
    }
    m[QStringLiteral("warnings")] = warns;
    return m;
}

QVariantList AppController::presetsForCurrentMode() const {
    QVariantList out;
    const auto mode = static_cast<f2o::ConvertMode>(current_mode_);
    for (const auto& p : f2o::PresetRegistry::for_mode(mode)) {
        QVariantMap item;
        item[QStringLiteral("id")] = QString::fromStdString(p.id);
        item[QStringLiteral("name")] = QString::fromStdString(p.name);
        item[QStringLiteral("description")] = QString::fromStdString(p.description);
        item[QStringLiteral("badge")] = QString::fromStdString(p.badge);
        item[QStringLiteral("container")] =
            QString::fromStdString(p.options.target_container).toUpper();
        out.push_back(item);
    }
    return out;
}

QVariantList AppController::videoEncoders() const {
    QVariantList list;
    list.push_back(QVariantMap{{"name", "auto"}, {"label", "自动匹配 (推荐)"}, {"hardware", false}});
    for (const auto& c : f2o::CodecCapabilityDetector::detect().video_encoders) {
        QString label = QString::fromStdString(c.name);
        if (c.is_hardware) label += QStringLiteral(" · 硬件加速");
        list.push_back(QVariantMap{
            {"name", QString::fromStdString(c.name)},
            {"label", label},
            {"hardware", c.is_hardware},
            {"desc", QString::fromStdString(c.description)},
        });
    }
    return list;
}

QVariantList AppController::audioEncoders() const {
    QVariantList list;
    list.push_back(QVariantMap{{"name", "auto"}, {"label", "自动匹配 (推荐)"}});
    for (const auto& c : f2o::CodecCapabilityDetector::detect().audio_encoders) {
        list.push_back(QVariantMap{
            {"name", QString::fromStdString(c.name)},
            {"label", QString::fromStdString(c.name) + QStringLiteral(" (") +
                          QString::fromStdString(c.codec_family).toUpper() + QStringLiteral(")")},
            {"desc", QString::fromStdString(c.description)},
        });
    }
    return list;
}

int AppController::maxConcurrency() const {
    return static_cast<int>(scheduler_.max_concurrency());
}

void AppController::setMaxConcurrency(int val) {
    val = std::clamp(val, 1, hardwareThreads());
    if (maxConcurrency() == val) return;
    scheduler_.set_max_concurrency(static_cast<std::size_t>(val));
    emit maxConcurrencyChanged();
}

int AppController::hardwareThreads() const {
    return static_cast<int>(std::max(2u, std::thread::hardware_concurrency()));
}

QString AppController::outputDirectory() const {
    return QString::fromStdString(output_dir_.string());
}

void AppController::setSaveToSourceFolder(bool enabled) {
    if (save_to_source_folder_ == enabled) return;
    save_to_source_folder_ = enabled;
    for (int i = 0; i < model_.count(); ++i) {
        if (auto* it = model_.itemAt(i); it && it->state == UiItemState::Ready) {
            replanRow(i);
        }
    }
    emit outputDirectoryChanged();
    emit selectedTaskChanged();
}

void AppController::setDarkTheme(bool dark) {
    if (dark_theme_ == dark) return;
    dark_theme_ = dark;
    emit darkThemeChanged();
}

int AppController::readyCount() const {
    int c = 0;
    for (int i = 0; i < model_.count(); ++i) {
        const auto s = model_.itemAt(i)->state;
        if (s == UiItemState::Ready || s == UiItemState::Failed || s == UiItemState::Canceled) {
            ++c;
        }
    }
    return c;
}

int AppController::activeCount() const {
    int c = 0;
    for (int i = 0; i < model_.count(); ++i) {
        const auto s = model_.itemAt(i)->state;
        if (s == UiItemState::Queued || s == UiItemState::Planning || s == UiItemState::Running) {
            ++c;
        }
    }
    return c;
}

int AppController::completedCount() const {
    int c = 0;
    for (int i = 0; i < model_.count(); ++i) {
        if (model_.itemAt(i)->state == UiItemState::Completed) {
            ++c;
        }
    }
    return c;
}

double AppController::overallProgress() const {
    int tracked = 0;
    double sum = 0.0;
    for (int i = 0; i < model_.count(); ++i) {
        const auto* it = model_.itemAt(i);
        if (it->state == UiItemState::Queued || it->state == UiItemState::Planning ||
            it->state == UiItemState::Running || it->state == UiItemState::Completed) {
            ++tracked;
            sum += (it->state == UiItemState::Completed) ? 100.0 : it->progress.percent;
        }
    }
    return tracked > 0 ? (sum / static_cast<double>(tracked)) : 0.0;
}

QString AppController::queueSummaryText() const {
    if (model_.count() == 0) {
        return QStringLiteral("拖入文件开始转换 · 快捷键 Ctrl+O 导入");
    }
    int remux_cnt = 0;
    int transcode_cnt = 0;
    for (int i = 0; i < model_.count(); ++i) {
        const auto* it = model_.itemAt(i);
        if (it->plan.has_value()) {
            if (it->plan->is_pure_remux) ++remux_cnt;
            else ++transcode_cnt;
        }
    }
    const int act = activeCount();
    const int done = completedCount();
    if (act > 0) {
        return QStringLiteral("正在处理 %1 项 · 已完成 %2/%3 · 总进度 %4%")
            .arg(act)
            .arg(done)
            .arg(model_.count())
            .arg(QString::number(overallProgress(), 'f', 0));
    }
    return QStringLiteral("共 %1 项（无损直通 %2 · 转码 %3）· 已完成 %4")
        .arg(model_.count())
        .arg(remux_cnt)
        .arg(transcode_cnt)
        .arg(done);
}

f2o::TranscodeOptions AppController::defaultOptionsForMedia(const f2o::MediaInfo& media) const {
    f2o::TranscodeOptions opts;
    if (media.has_video()) {
        if (current_mode_ == static_cast<int>(f2o::ConvertMode::VideoToAudio)) {
            opts.mode = f2o::ConvertMode::VideoToAudio;
            opts.target_container = "m4a";
            opts.smart_remux = true;
            opts.cover_mode = f2o::CoverMode::ExtractVideoFrame;
        } else {
            opts.mode = f2o::ConvertMode::VideoToVideo;
            opts.target_container = "mp4";
            opts.smart_remux = true;
        }
    } else {
        opts.mode = f2o::ConvertMode::AudioToAudio;
        opts.target_container =
            (media.has_audio() && media.audio->codec_name == "mp3") ? "flac" : "mp3";
        opts.smart_remux = true;
        opts.audio_bitrate_bps = 320000;
        opts.cover_mode = f2o::CoverMode::KeepOriginal;
    }
    return opts;
}

void AppController::addFileUrls(const QList<QUrl>& urls) {
    QStringList paths;
    for (const auto& u : urls) {
        if (u.isLocalFile()) {
            paths << u.toLocalFile();
        } else if (!u.toString().isEmpty()) {
            paths << u.toString();
        }
    }
    addLocalPaths(paths);
}

void AppController::addLocalPaths(const QStringList& paths) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& raw : paths) {
        const std::filesystem::path p(raw.toStdString());
        if (std::filesystem::is_directory(p, ec)) {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(p, ec)) {
                if (entry.is_regular_file(ec) && is_supported_media_extension(entry.path())) {
                    files.push_back(entry.path());
                }
            }
        } else if (std::filesystem::is_regular_file(p, ec)) {
            files.push_back(p);
        }
    }

    int added = 0;
    int first_new_row = -1;
    for (const auto& file : files) {
        auto probe_res = f2o::MediaProber::probe(file);
        if (!probe_res) {
            emit toastTriggered(
                QStringLiteral("导入失败"),
                QStringLiteral("无法读取 %1").arg(QString::fromStdString(file.filename().string())),
                QStringLiteral("error"), -1);
            continue;
        }

        UiTaskItem item;
        item.ui_id = next_ui_id_++;
        item.input_path = file;
        item.media = std::move(probe_res).value();
        item.options = defaultOptionsForMedia(item.media);
        item.state = UiItemState::Ready;

        const int row = model_.appendItem(std::move(item));
        replanRow(row);
        if (first_new_row < 0) first_new_row = row;
        ++added;
    }

    if (added > 0) {
        if (selected_index_ < 0 || selected_index_ >= model_.count()) {
            setSelectedIndex(first_new_row);
        } else {
            emit selectedTaskChanged();
        }
        emit countsChanged();
        setStatusBanner(QStringLiteral("已导入 %1 个媒体文件，已完成编码探测与无损直通分析").arg(added));
    }
}

void AppController::setOutputDirectoryUrl(const QUrl& url) {
    const QString local = url.isLocalFile() ? url.toLocalFile() : url.toString();
    if (local.isEmpty()) return;
    output_dir_ = std::filesystem::path(local.toStdString());
    save_to_source_folder_ = false;
    for (int i = 0; i < model_.count(); ++i) {
        if (auto* it = model_.itemAt(i); it && it->state == UiItemState::Ready) {
            replanRow(i);
        }
    }
    emit outputDirectoryChanged();
    emit selectedTaskChanged();
}

void AppController::applyPreset(const QString& presetId, bool applyToAll) {
    auto preset = f2o::PresetRegistry::find_by_id(presetId.toStdString());
    if (!preset) return;

    auto apply_to_row = [&](int row) {
        auto* item = model_.itemAt(row);
        if (!item) return;
        if (item->state != UiItemState::Ready && item->state != UiItemState::Failed &&
            item->state != UiItemState::Canceled) {
            return;
        }
        auto saved_meta = item->options.metadata_overrides;
        auto saved_start = item->options.start_sec;
        auto saved_end = item->options.end_sec;
        item->options = preset->options;
        item->options.metadata_overrides = std::move(saved_meta);
        item->options.start_sec = saved_start;
        item->options.end_sec = saved_end;
        replanRow(row);
    };

    if (applyToAll) {
        for (int i = 0; i < model_.count(); ++i) apply_to_row(i);
    } else if (selected_index_ >= 0) {
        apply_to_row(selected_index_);
    }

    current_mode_ = static_cast<int>(preset->options.mode);
    emit currentModeChanged();
    emit countsChanged();
    emit selectedTaskChanged();
    emit toastTriggered(
        QStringLiteral("已切换预设"),
        QStringLiteral("已应用「%1」%2")
            .arg(QString::fromStdString(preset->name))
            .arg(applyToAll ? QStringLiteral("到全部待转换任务") : QString()),
        QStringLiteral("info"), -1);
}

void AppController::applySelectedConfigToAll() {
    const auto* src = model_.itemAt(selected_index_);
    if (!src) return;
    const auto copied_opts = src->options;

    int updated = 0;
    for (int i = 0; i < model_.count(); ++i) {
        if (i == selected_index_) continue;
        auto* dst = model_.itemAt(i);
        if (!dst) continue;
        if (dst->state != UiItemState::Ready && dst->state != UiItemState::Failed &&
            dst->state != UiItemState::Canceled) {
            continue;
        }
        auto saved_meta = dst->options.metadata_overrides;
        auto saved_start = dst->options.start_sec;
        auto saved_end = dst->options.end_sec;
        dst->options = copied_opts;
        dst->options.metadata_overrides = std::move(saved_meta);
        dst->options.start_sec = saved_start;
        dst->options.end_sec = saved_end;
        replanRow(i);
        ++updated;
    }
    emit countsChanged();
    emit toastTriggered(
        QStringLiteral("批量同步完成"),
        QStringLiteral("已将当前格式与参数同步到其余 %1 个待转换任务").arg(updated),
        QStringLiteral("success"), -1);
}

void AppController::restoreSmartRemuxForSelected() {
    auto* item = model_.itemAt(selected_index_);
    if (!item) return;
    if (item->state != UiItemState::Ready && item->state != UiItemState::Failed &&
        item->state != UiItemState::Canceled) {
        return;
    }
    auto& o = item->options;
    o.smart_remux = true;
    o.video_encoder = "auto";
    o.audio_encoder = "auto";
    o.width = 0;
    o.height = 0;
    o.fps = 0.0;
    o.quality_mode = f2o::QualityControlMode::Crf;
    o.sample_rate = 0;
    o.channels = 0;
    o.normalize_loudness = false;
    replanRow(selected_index_);
    emit countsChanged();
    emit selectedTaskChanged();
    emit toastTriggered(QStringLiteral("已恢复无损直通"),
                        QStringLiteral("已重置阻断直通的重编码选项，将以秒级零损失拷贝输出"),
                        QStringLiteral("success"), -1);
}

void AppController::updateSelectedOptions(const QVariantMap& patch, bool applyToAll) {
    auto patch_row = [&](int row) {
        auto* item = model_.itemAt(row);
        if (!item) return;
        if (item->state != UiItemState::Ready && item->state != UiItemState::Failed &&
            item->state != UiItemState::Canceled) {
            return;
        }
        auto& o = item->options;
        if (patch.contains("mode")) o.mode = static_cast<f2o::ConvertMode>(patch["mode"].toInt());
        if (patch.contains("targetContainer")) {
            o.target_container = patch["targetContainer"].toString().toStdString();
        }
        if (patch.contains("smartRemux")) o.smart_remux = patch["smartRemux"].toBool();
        if (patch.contains("videoEncoder")) {
            o.video_encoder = patch["videoEncoder"].toString().toStdString();
        }
        if (patch.contains("preferHardware")) o.prefer_hardware = patch["preferHardware"].toBool();
        if (patch.contains("width")) o.width = patch["width"].toInt();
        if (patch.contains("height")) o.height = patch["height"].toInt();
        if (patch.contains("fps")) o.fps = patch["fps"].toDouble();
        if (patch.contains("qualityMode")) {
            o.quality_mode = static_cast<f2o::QualityControlMode>(patch["qualityMode"].toInt());
        }
        if (patch.contains("crf")) o.crf = patch["crf"].toInt();
        if (patch.contains("videoBitrateKbps")) {
            o.video_bitrate_bps = patch["videoBitrateKbps"].toLongLong() * 1000;
        }
        if (patch.contains("encoderPreset")) {
            o.encoder_preset = patch["encoderPreset"].toString().toStdString();
        }
        if (patch.contains("targetSizeMb")) {
            o.target_size_bytes = static_cast<std::uint64_t>(
                std::max(0.0, patch["targetSizeMb"].toDouble()) * 1024.0 * 1024.0);
        }
        if (patch.contains("twoPass")) o.two_pass = patch["twoPass"].toBool();
        if (patch.contains("stripAudio")) o.strip_audio = patch["stripAudio"].toBool();
        if (patch.contains("audioEncoder")) {
            o.audio_encoder = patch["audioEncoder"].toString().toStdString();
        }
        if (patch.contains("sampleRate")) o.sample_rate = patch["sampleRate"].toInt();
        if (patch.contains("channels")) o.channels = patch["channels"].toInt();
        if (patch.contains("audioBitrateKbps")) {
            o.audio_bitrate_bps = patch["audioBitrateKbps"].toLongLong() * 1000;
        }
        if (patch.contains("normalizeLoudness")) {
            o.normalize_loudness = patch["normalizeLoudness"].toBool();
        }
        if (patch.contains("targetLufs")) o.target_lufs = patch["targetLufs"].toDouble();
        if (patch.contains("trimEnabled")) {
            if (!patch["trimEnabled"].toBool()) {
                o.start_sec.reset();
                o.end_sec.reset();
            } else {
                o.start_sec = patch.value("startSec", 0.0).toDouble();
                o.end_sec = patch.value("endSec", item->media.duration_sec).toDouble();
            }
        } else {
            if (patch.contains("startSec")) o.start_sec = patch["startSec"].toDouble();
            if (patch.contains("endSec")) o.end_sec = patch["endSec"].toDouble();
        }
        if (patch.contains("preserveMetadata")) {
            o.preserve_metadata = patch["preserveMetadata"].toBool();
        }
        if (patch.contains("coverMode")) {
            o.cover_mode = static_cast<f2o::CoverMode>(patch["coverMode"].toInt());
        }
        if (patch.contains("coverFrameTimeSec")) {
            o.cover_frame_time_sec = patch["coverFrameTimeSec"].toDouble();
        }
        replanRow(row);
    };

    if (applyToAll) {
        for (int i = 0; i < model_.count(); ++i) patch_row(i);
    } else if (selected_index_ >= 0) {
        patch_row(selected_index_);
    }
    emit countsChanged();
    emit selectedTaskChanged();
}

void AppController::updateSelectedMetadata(const QVariantMap& meta) {
    auto* item = model_.itemAt(selected_index_);
    if (!item) return;
    for (auto it = meta.constBegin(); it != meta.constEnd(); ++it) {
        item->options.metadata_overrides[it.key().toStdString()] =
            it.value().toString().toStdString();
    }
    emit selectedTaskChanged();
}

void AppController::setSelectedExternalCoverUrl(const QUrl& url) {
    auto* item = model_.itemAt(selected_index_);
    if (!item) return;
    const QString local = url.isLocalFile() ? url.toLocalFile() : url.toString();
    if (local.isEmpty()) return;
    item->options.external_cover_path = local.toStdString();
    item->options.cover_mode = f2o::CoverMode::ExternalImage;
    replanRow(selected_index_);
    emit selectedTaskChanged();
}

void AppController::replanRow(int row) {
    auto* item = model_.itemAt(row);
    if (!item) return;

    const std::filesystem::path target_dir =
        save_to_source_folder_ ? std::filesystem::path{} : output_dir_;
    item->output_path = f2o::PathProvider::make_output_path(
        item->input_path, target_dir, item->options.target_container);

    auto res = f2o::SmartPlanner::plan(item->media, item->options,
                                       f2o::CodecCapabilityDetector::detect());
    if (res) {
        item->plan = std::move(res).value();
        item->plan_error.clear();
    } else {
        item->plan.reset();
        item->plan_error = res.error().message;
    }
    model_.notifyRowChanged(row);
}

void AppController::startTask(int index) {
    auto* item = model_.itemAt(index);
    if (!item) return;
    if (item->state != UiItemState::Ready && item->state != UiItemState::Failed &&
        item->state != UiItemState::Canceled) {
        return;
    }
    replanRow(index);
    if (!item->plan.has_value()) {
        item->state = UiItemState::Failed;
        item->error_message = item->plan_error;
        model_.notifyRowChanged(index);
        emit countsChanged();
        emit toastTriggered(QStringLiteral("无法开始任务"),
                            QString::fromStdString(item->plan_error), QStringLiteral("error"),
                            index);
        return;
    }
    item->state = UiItemState::Queued;
    item->progress = f2o::ProgressInfo{};
    item->stats.reset();
    item->error_message.clear();
    item->scheduler_id =
        scheduler_.enqueue(item->input_path, item->output_path, item->options, item->media);
    model_.notifyRowChanged(index);
    emit countsChanged();
    emit overallProgressChanged();
    if (index == selected_index_) emit selectedTaskChanged();
}

void AppController::startAll() {
    int started = 0;
    for (int i = 0; i < model_.count(); ++i) {
        const auto* item = model_.itemAt(i);
        if (item && (item->state == UiItemState::Ready || item->state == UiItemState::Failed ||
                     item->state == UiItemState::Canceled)) {
            startTask(i);
            ++started;
        }
    }
    if (started > 0) {
        setStatusBanner(QStringLiteral("已提交 %1 个任务到并发线程池（并发度 %2）")
                            .arg(started)
                            .arg(maxConcurrency()));
    }
}

void AppController::cancelTask(int index) {
    auto* item = model_.itemAt(index);
    if (!item || item->scheduler_id == 0) return;
    scheduler_.cancel(item->scheduler_id);
}

void AppController::cancelAll() {
    scheduler_.cancel_all();
    emit toastTriggered(QStringLiteral("已取消队列"), QStringLiteral("所有运行中与排队中任务已停止"),
                        QStringLiteral("warning"), -1);
}

void AppController::retryTask(int index) {
    startTask(index);
}

void AppController::removeTask(int index) {
    auto* item = model_.itemAt(index);
    if (!item) return;
    if (item->scheduler_id != 0 &&
        (item->state == UiItemState::Queued || item->state == UiItemState::Planning ||
         item->state == UiItemState::Running)) {
        scheduler_.cancel(item->scheduler_id);
    }
    model_.removeRowAt(index);
    if (selected_index_ >= model_.count()) {
        selected_index_ = model_.count() - 1;
    }
    emit selectedTaskChanged();
    emit countsChanged();
    emit overallProgressChanged();
}

void AppController::clearCompleted() {
    model_.clearCompleted();
    if (selected_index_ >= model_.count()) {
        selected_index_ = model_.count() - 1;
    }
    emit selectedTaskChanged();
    emit countsChanged();
    emit overallProgressChanged();
}

void AppController::clearAll() {
    scheduler_.cancel_all();
    model_.clearAll();
    selected_index_ = -1;
    emit selectedTaskChanged();
    emit countsChanged();
    emit overallProgressChanged();
}

void AppController::openOutputFolder(int index) {
    const auto* item = model_.itemAt(index);
    if (!item) return;
    const auto dir = item->output_path.parent_path();
    QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(dir.string())));
}

void AppController::openDefaultOutputFolder() {
    std::error_code ec;
    std::filesystem::create_directories(output_dir_, ec);
    QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(output_dir_.string())));
}

QString AppController::buildCoverPreviewUrl(int index, double timestampSec, int revision) const {
    const auto* item = model_.itemAt(index);
    if (!item) return QString();

    const auto& o = item->options;
    if (o.cover_mode == f2o::CoverMode::ExtractVideoFrame && item->media.has_video()) {
        const auto ts_ms = static_cast<qint64>(std::max(0.0, timestampSec) * 1000.0);
        return QStringLiteral("image://cover/frame/%1/%2/%3")
            .arg(revision)
            .arg(ts_ms)
            .arg(TaskListModel::encodePathBase64Url(item->input_path));
    }
    if (o.cover_mode == f2o::CoverMode::KeepOriginal && item->media.has_attached_cover) {
        return QStringLiteral("image://cover/embedded/%1/0/%2")
            .arg(revision)
            .arg(TaskListModel::encodePathBase64Url(item->input_path));
    }
    if (o.cover_mode == f2o::CoverMode::ExternalImage && !o.external_cover_path.empty()) {
        return QStringLiteral("image://cover/file/%1/0/%2")
            .arg(revision)
            .arg(TaskListModel::encodePathBase64Url(o.external_cover_path));
    }
    return QString();
}

void AppController::setStatusBanner(const QString& msg) {
    if (status_banner_ == msg) return;
    status_banner_ = msg;
    emit statusBannerChanged();
}

void AppController::onSchedulerTaskUpdated(const f2o::TaskSnapshot& snap) {
    const int row = model_.findRowBySchedulerId(snap.id);
    if (row < 0) return;
    auto* item = model_.itemAt(row);
    item->state = map_scheduler_state(snap.state);
    item->progress = snap.progress;
    item->stats = snap.stats;
    item->error_message = snap.error_message;
    if (snap.plan.has_value()) {
        item->plan = snap.plan;
    }
    model_.notifyRowChanged(row);
    emit countsChanged();
    emit overallProgressChanged();
    if (row == selected_index_) {
        emit selectedTaskChanged();
    }
    if (snap.state == f2o::TaskState::Completed && snap.stats.has_value()) {
        const QString detail = QStringLiteral("%1 · %2 · 耗时 %3s")
                                   .arg(QString::fromStdString(snap.output_path.filename().string()))
                                   .arg(TaskListModel::formatBytes(snap.stats->output_bytes))
                                   .arg(QString::number(snap.stats->elapsed_sec, 'f', 2));
        setStatusBanner(QStringLiteral("转换完成：") + detail);
        emit toastTriggered(QStringLiteral("转换完成"), detail, QStringLiteral("success"), row);
    } else if (snap.state == f2o::TaskState::Failed) {
        emit toastTriggered(QStringLiteral("转换失败"),
                            QString::fromStdString(snap.error_message), QStringLiteral("error"),
                            row);
    }
}

void AppController::onSchedulerTaskProgress(std::uint64_t scheduler_id,
                                            const f2o::ProgressInfo& prog) {
    const int row = model_.findRowBySchedulerId(scheduler_id);
    if (row < 0) return;
    auto* item = model_.itemAt(row);
    item->progress = prog;
    model_.notifyRowChanged(row, {TaskListModel::ProgressRole, TaskListModel::SpeedTextRole,
                                  TaskListModel::EtaTextRole, TaskListModel::PassTextRole,
                                  TaskListModel::OutputSizeTextRole});
    emit overallProgressChanged();
    emit countsChanged();
}

}  // namespace f2o::ui
