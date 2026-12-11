#pragma once

#include <cstdint>

#ifndef DSY_SDRAM_BSS
#define DSY_SDRAM_BSS
#endif

namespace three_track_looper_storage {
static constexpr uint32_t TrackCount = 3;
static constexpr uint32_t MaxFrames = 48000u * 60u;
static int16_t buffers[TrackCount][MaxFrames][2] DSY_SDRAM_BSS;
}

class ThreeTrackLooper {
public:
    static constexpr uint8_t TrackCount = three_track_looper_storage::TrackCount;
    static constexpr uint32_t MaxFrames = three_track_looper_storage::MaxFrames;

    enum class State : uint8_t {
        Empty,
        Armed,
        Recording,
        Playing,
        Paused,
    };

    struct StereoFrame {
        float left;
        float right;
    };

    struct TrackStatus {
        State state;
        uint32_t length_frames;
        uint32_t position_frames;
        float length_seconds;
    };

    void Init(float sample_rate) {
        sample_rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        for (uint8_t track = 0; track < TrackCount; ++track) tracks_[track] = {};
        master_length_ = 0;
        transport_position_ = 0;
    }

    bool Trigger(uint8_t track) {
        if (!ValidTrack(track)) return false;
        Track& target = tracks_[track];
        switch (target.state) {
            case State::Empty:
                if (master_length_ > 0) {
                    target.length = master_length_;
                    target.state = State::Armed;
                    break;
                }
                if (InitialRecordingActive()) return false;
                target.length = 0;
                target.recorded_frames = 0;
                target.state = State::Recording;
                break;
            case State::Armed:
                target = {};
                break;
            case State::Recording:
                if (master_length_ == 0) FinalizeInitialRecording(target);
                else target.stop_requested = true;
                break;
            case State::Playing:
                target.state = State::Paused;
                break;
            case State::Paused:
                target.state = State::Playing;
                break;
        }
        return true;
    }

    bool Clear(uint8_t track) {
        if (!ValidTrack(track)) return false;
        tracks_[track] = {};
        if (!AnyTrackActive()) {
            master_length_ = 0;
            transport_position_ = 0;
        }
        return true;
    }

    StereoFrame Process(float left, float right) {
        StereoFrame output = {left, right};
        if (master_length_ == 0) {
            for (uint8_t track = 0; track < TrackCount; ++track) {
                Track& current = tracks_[track];
                if (current.state != State::Recording) continue;
                three_track_looper_storage::buffers[track][current.length][0] = FloatToSample(left);
                three_track_looper_storage::buffers[track][current.length][1] = FloatToSample(right);
                ++current.length;
                ++current.recorded_frames;
                if (current.length >= MaxFrames) FinalizeInitialRecording(current);
                break;
            }
            return output;
        }

        const uint32_t position = transport_position_;
        for (uint8_t track = 0; track < TrackCount; ++track) {
            Track& current = tracks_[track];
            if (current.state == State::Armed && position == 0) {
                current.state = State::Recording;
                current.recorded_frames = 0;
            }
            if (current.state == State::Recording) {
                three_track_looper_storage::buffers[track][position][0]
                    = current.stop_requested ? 0 : FloatToSample(left);
                three_track_looper_storage::buffers[track][position][1]
                    = current.stop_requested ? 0 : FloatToSample(right);
                if (++current.recorded_frames >= master_length_) current.state = State::Playing;
            } else if (current.state == State::Playing) {
                output.left += SampleToFloat(
                    three_track_looper_storage::buffers[track][position][0]);
                output.right += SampleToFloat(
                    three_track_looper_storage::buffers[track][position][1]);
            }
        }
        transport_position_ = position + 1 >= master_length_ ? 0 : position + 1;
        return output;
    }

    TrackStatus GetStatus(uint8_t track) const {
        if (!ValidTrack(track)) return {State::Empty, 0, 0, 0.0f};
        const Track& current = tracks_[track];
        return {
            current.state,
            current.length,
            current.state == State::Empty || master_length_ == 0 ? 0 : transport_position_,
            static_cast<float>(current.length) / sample_rate_,
        };
    }

    uint32_t GetMasterLength() const { return master_length_; }
    uint32_t GetTransportPosition() const { return transport_position_; }

    static const char* StateName(State state) {
        switch (state) {
            case State::Empty: return "empty";
            case State::Armed: return "armed";
            case State::Recording: return "recording";
            case State::Playing: return "playing";
            case State::Paused: return "paused";
            default: return "empty";
        }
    }

private:
    struct Track {
        State state = State::Empty;
        uint32_t length = 0;
        uint32_t recorded_frames = 0;
        bool stop_requested = false;
    };

    bool InitialRecordingActive() const {
        for (uint8_t track = 0; track < TrackCount; ++track) {
            if (tracks_[track].state == State::Recording) return true;
        }
        return false;
    }

    bool AnyTrackActive() const {
        for (uint8_t track = 0; track < TrackCount; ++track) {
            if (tracks_[track].state != State::Empty) return true;
        }
        return false;
    }

    void FinalizeInitialRecording(Track& track) {
        if (track.length == 0) {
            track = {};
            return;
        }
        master_length_ = track.length;
        transport_position_ = 0;
        track.recorded_frames = track.length;
        track.state = State::Playing;
    }

    static bool ValidTrack(uint8_t track) {
        return track < TrackCount;
    }

    static int16_t FloatToSample(float value) {
        if (value < -1.0f) value = -1.0f;
        if (value > 0.999969f) value = 0.999969f;
        return static_cast<int16_t>(value * 32768.0f);
    }

    static float SampleToFloat(int16_t value) {
        return static_cast<float>(value) / 32768.0f;
    }

    Track tracks_[TrackCount] = {};
    float sample_rate_ = 48000.0f;
    uint32_t master_length_ = 0;
    uint32_t transport_position_ = 0;
};