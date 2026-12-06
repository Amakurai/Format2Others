#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <cstdint>
#include <filesystem>

#include "bridge/task_list_model.hpp"
#include "f2o/engine/task_scheduler.hpp"

namespace f2o::ui {

class AppController : public QObject {
    Q_OBJECT

    Q_PROPERTY(QObject* taskModel READ taskModel CONSTANT)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectedTaskChanged)
    Q_PROPERTY(QVariantMap selectedTask READ selectedTask NOTIFY selectedTaskChanged)
    Q_PROPERTY(int currentMode READ currentMode WRITE setCurrentMode NOTIFY currentModeChanged)
    Q_PROPERTY(QVariantList presetsForCurrentMode READ presetsForCurrentMode NOTIFY currentModeChanged)
    Q_PROPERTY(QVariantList videoEncoders READ videoEncoders CONSTANT)
    Q_PROPERTY(QVariantList audioEncoders READ audioEncoders CONSTANT)
    Q_PROPERTY(int maxConcurrency READ maxConcurrency WRITE setMaxConcurrency NOTIFY maxConcurrencyChanged)
    Q_PROPERTY(int hardwareThreads READ hardwareThreads CONSTANT)
    Q_PROPERTY(QString outputDirectory READ outputDirectory NOTIFY outputDirectoryChanged)
    Q_PROPERTY(bool saveToSourceFolder READ saveToSourceFolder WRITE setSaveToSourceFolder NOTIFY outputDirectoryChanged)
    Q_PROPERTY(bool darkTheme READ darkTheme WRITE setDarkTheme NOTIFY darkThemeChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int readyCount READ readyCount NOTIFY countsChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY countsChanged)
    Q_PROPERTY(int completedCount READ completedCount NOTIFY countsChanged)
    Q_PROPERTY(double overallProgress READ overallProgress NOTIFY overallProgressChanged)
    Q_PROPERTY(QString queueSummaryText READ queueSummaryText NOTIFY countsChanged)
    Q_PROPERTY(QString statusBanner READ statusBanner NOTIFY statusBannerChanged)

public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;

    QObject* taskModel() { return &model_; }

    int selectedIndex() const { return selected_index_; }
    void setSelectedIndex(int idx);
    QVariantMap selectedTask() const;

    int currentMode() const { return current_mode_; }
    void setCurrentMode(int mode);

    QVariantList presetsForCurrentMode() const;
    QVariantList videoEncoders() const;
    QVariantList audioEncoders() const;

    int maxConcurrency() const;
    void setMaxConcurrency(int val);
    int hardwareThreads() const;

    QString outputDirectory() const;
    bool saveToSourceFolder() const { return save_to_source_folder_; }
    void setSaveToSourceFolder(bool enabled);

    bool darkTheme() const { return dark_theme_; }
    void setDarkTheme(bool dark);

    int totalCount() const { return model_.count(); }
    int readyCount() const;
    int activeCount() const;
    int completedCount() const;
    double overallProgress() const;
    QString queueSummaryText() const;
    QString statusBanner() const { return status_banner_; }

    Q_INVOKABLE void addFileUrls(const QList<QUrl>& urls);
    Q_INVOKABLE void addLocalPaths(const QStringList& paths);
    Q_INVOKABLE void setOutputDirectoryUrl(const QUrl& url);
    Q_INVOKABLE void applyPreset(const QString& presetId, bool applyToAll = false);
    Q_INVOKABLE void applySelectedConfigToAll();
    Q_INVOKABLE void restoreSmartRemuxForSelected();
    Q_INVOKABLE void updateSelectedOptions(const QVariantMap& patch, bool applyToAll = false);
    Q_INVOKABLE void updateSelectedMetadata(const QVariantMap& meta);
    Q_INVOKABLE void setSelectedExternalCoverUrl(const QUrl& url);
    Q_INVOKABLE void selectAdjacentTask(int delta);

    Q_INVOKABLE void startAll();
    Q_INVOKABLE void startTask(int index);
    Q_INVOKABLE void cancelTask(int index);
    Q_INVOKABLE void cancelAll();
    Q_INVOKABLE void retryTask(int index);
    Q_INVOKABLE void removeTask(int index);
    Q_INVOKABLE void clearCompleted();
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE void openOutputFolder(int index);
    Q_INVOKABLE void openDefaultOutputFolder();
    Q_INVOKABLE QString buildCoverPreviewUrl(int index, double timestampSec, int revision) const;

signals:
    void selectedTaskChanged();
    void currentModeChanged();
    void maxConcurrencyChanged();
    void outputDirectoryChanged();
    void darkThemeChanged();
    void countsChanged();
    void overallProgressChanged();
    void statusBannerChanged();
    void toastTriggered(const QString& title,
                        const QString& detail,
                        const QString& kind,
                        int taskIndex);

private:
    void replanRow(int row);
    void setStatusBanner(const QString& msg);
    void onSchedulerTaskUpdated(const f2o::TaskSnapshot& snap);
    void onSchedulerTaskProgress(std::uint64_t scheduler_id, const f2o::ProgressInfo& prog);
    f2o::TranscodeOptions defaultOptionsForMedia(const f2o::MediaInfo& media) const;

    TaskListModel model_;
    f2o::TaskScheduler scheduler_;
    std::filesystem::path output_dir_;
    bool save_to_source_folder_ = true;
    std::uint64_t next_ui_id_ = 1;
    int selected_index_ = -1;
    int current_mode_ = 0;  // 0=VideoToVideo, 1=AudioToAudio, 2=VideoToAudio
    bool dark_theme_ = false;  // Warm Apple Light Theme by default
    QString status_banner_;
};

}  // namespace f2o::ui
