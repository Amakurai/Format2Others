#include "f2o/model/presets.hpp"

#include <algorithm>

namespace f2o {

bool SystemCapabilities::has_encoder(const std::string& name) const {
    auto match = [&name](const EncoderCapability& cap) { return cap.name == name; };
    return std::any_of(video_encoders.begin(), video_encoders.end(), match) ||
           std::any_of(audio_encoders.begin(), audio_encoders.end(), match);
}

std::string to_string(ConvertMode mode) {
    switch (mode) {
        case ConvertMode::VideoToVideo:
            return "video2video";
        case ConvertMode::AudioToAudio:
            return "audio2audio";
        case ConvertMode::VideoToAudio:
            return "video2audio";
    }
    return "unknown";
}

std::string to_string(TaskState state) {
    switch (state) {
        case TaskState::Queued:
            return "queued";
        case TaskState::Planning:
            return "planning";
        case TaskState::Running:
            return "running";
        case TaskState::Completed:
            return "completed";
        case TaskState::Failed:
            return "failed";
        case TaskState::Canceled:
            return "canceled";
    }
    return "unknown";
}

std::string to_string(StreamAction action) {
    switch (action) {
        case StreamAction::Drop:
            return "drop";
        case StreamAction::Copy:
            return "copy";
        case StreamAction::Transcode:
            return "transcode";
    }
    return "unknown";
}

const std::vector<Preset>& PresetRegistry::all() {
    static const std::vector<Preset> presets = []() {
        std::vector<Preset> list;

        // 1. Smart Remux (MP4)
        {
            Preset p;
            p.id = "smart_remux_mp4";
            p.name = "智能无损直通 MP4";
            p.description = "源编码兼容时直接封装拷贝（秒级完成、零画质损失），否则自动转 H.264+AAC";
            p.badge = "无损极速";
            p.options.mode = ConvertMode::VideoToVideo;
            p.options.target_container = "mp4";
            p.options.smart_remux = true;
            p.options.video_encoder = "auto";
            p.options.audio_encoder = "auto";
            p.options.crf = 20;
            p.options.audio_bitrate_bps = 192000;
            list.push_back(std::move(p));
        }

        // 2. Balanced HQ MP4
        {
            Preset p;
            p.id = "video_hq_mp4";
            p.name = "高清均衡 MP4 (H.264)";
            p.description = "全平台通用 H.264 (CRF 20) + AAC 192k，兼顾清晰度与体积";
            p.badge = "通用推荐";
            p.options.mode = ConvertMode::VideoToVideo;
            p.options.target_container = "mp4";
            p.options.smart_remux = false;
            p.options.video_encoder = "libx264";
            p.options.audio_encoder = "aac";
            p.options.crf = 20;
            p.options.encoder_preset = "medium";
            p.options.audio_bitrate_bps = 192000;
            list.push_back(std::move(p));
        }

        // 3. Compact HEVC
        {
            Preset p;
            p.id = "video_compact_hevc";
            p.name = "高压缩率 H.265 (HEVC)";
            p.description = "H.265 高效压缩，同等画质体积减少约 35%~45%";
            p.badge = "极致省空间";
            p.options.mode = ConvertMode::VideoToVideo;
            p.options.target_container = "mp4";
            p.options.smart_remux = false;
            p.options.video_encoder = "libx265";
            p.options.audio_encoder = "aac";
            p.options.crf = 26;
            p.options.encoder_preset = "medium";
            p.options.audio_bitrate_bps = 128000;
            list.push_back(std::move(p));
        }

        // 4. WebM VP9
        {
            Preset p;
            p.id = "video_web_webm";
            p.name = "网页高清 WebM (VP9 + Opus)";
            p.description = "开放免版税编码，适合浏览器与现代流媒体播放";
            p.badge = "开放标准";
            p.options.mode = ConvertMode::VideoToVideo;
            p.options.target_container = "webm";
            p.options.smart_remux = true;
            p.options.video_encoder = "libvpx-vp9";
            p.options.audio_encoder = "libopus";
            p.options.crf = 30;
            p.options.audio_bitrate_bps = 128000;
            list.push_back(std::move(p));
        }

        // 5. Video to Audio: Lossless Stream Copy (M4A)
        {
            Preset p;
            p.id = "extract_audio_m4a_fast";
            p.name = "视频极速提取音频 (M4A)";
            p.description = "源音轨为 AAC 时直接无损抽取，不重编码并可从视频截帧作封面";
            p.badge = "秒级提取";
            p.options.mode = ConvertMode::VideoToAudio;
            p.options.target_container = "m4a";
            p.options.smart_remux = true;
            p.options.audio_encoder = "aac";
            p.options.audio_bitrate_bps = 192000;
            p.options.cover_mode = CoverMode::ExtractVideoFrame;
            list.push_back(std::move(p));
        }

        // 6. Video to Audio: MP3 320k
        {
            Preset p;
            p.id = "extract_audio_mp3_320k";
            p.name = "视频提取高音质 MP3 (320k)";
            p.description = "通用 MP3 320kbps，自动保留元数据并支持视频抽帧内嵌 ID3 封面";
            p.badge = "全设备兼容";
            p.options.mode = ConvertMode::VideoToAudio;
            p.options.target_container = "mp3";
            p.options.smart_remux = true;
            p.options.audio_encoder = "libmp3lame";
            p.options.audio_bitrate_bps = 320000;
            p.options.cover_mode = CoverMode::ExtractVideoFrame;
            list.push_back(std::move(p));
        }

        // 7. Audio: Lossless FLAC
        {
            Preset p;
            p.id = "audio_lossless_flac";
            p.name = "无损音频 FLAC";
            p.description = "无损压缩音频格式，完整保留母带级音质、标签与专辑封面";
            p.badge = "无损音质";
            p.options.mode = ConvertMode::AudioToAudio;
            p.options.target_container = "flac";
            p.options.smart_remux = true;
            p.options.audio_encoder = "flac";
            p.options.audio_bitrate_bps = 0;
            p.options.cover_mode = CoverMode::KeepOriginal;
            list.push_back(std::move(p));
        }

        // 8. Audio: High-Quality MP3 320k
        {
            Preset p;
            p.id = "audio_mp3_320k";
            p.name = "高音质 MP3 (320kbps)";
            p.description = "几乎兼容全部手机、车载与播放器，保留 ID3 标签与封面";
            p.badge = "经典通用";
            p.options.mode = ConvertMode::AudioToAudio;
            p.options.target_container = "mp3";
            p.options.smart_remux = true;
            p.options.audio_encoder = "libmp3lame";
            p.options.audio_bitrate_bps = 320000;
            p.options.cover_mode = CoverMode::KeepOriginal;
            list.push_back(std::move(p));
        }

        // 9. Audio: Podcast / Voice Opus + Loudnorm
        {
            Preset p;
            p.id = "audio_podcast_opus";
            p.name = "播客/语音均衡 Opus (-16 LUFS)";
            p.description = "开启 EBU R128 响度标准化，音量平稳且文件体积小巧";
            p.badge = "响度均衡";
            p.options.mode = ConvertMode::AudioToAudio;
            p.options.target_container = "opus";
            p.options.smart_remux = false;
            p.options.audio_encoder = "libopus";
            p.options.audio_bitrate_bps = 96000;
            p.options.normalize_loudness = true;
            p.options.target_lufs = -16.0;
            list.push_back(std::move(p));
        }

        // 10. Audio: Uncompressed WAV PCM
        {
            Preset p;
            p.id = "audio_wav_pcm";
            p.name = "标准无压缩 WAV (16-bit PCM)";
            p.description = "适合剪辑软件、采样制作与后期处理";
            p.badge = "后期制作";
            p.options.mode = ConvertMode::AudioToAudio;
            p.options.target_container = "wav";
            p.options.smart_remux = true;
            p.options.audio_encoder = "pcm_s16le";
            p.options.audio_bitrate_bps = 0;
            p.options.cover_mode = CoverMode::None;
            list.push_back(std::move(p));
        }

        return list;
    }();
    return presets;
}

std::vector<Preset> PresetRegistry::for_mode(ConvertMode mode) {
    std::vector<Preset> filtered;
    for (const auto& preset : all()) {
        if (preset.options.mode == mode) {
            filtered.push_back(preset);
        }
    }
    return filtered;
}

std::optional<Preset> PresetRegistry::find_by_id(const std::string& id) {
    for (const auto& preset : all()) {
        if (preset.id == id) {
            return preset;
        }
    }
    return std::nullopt;
}

}  // namespace f2o
