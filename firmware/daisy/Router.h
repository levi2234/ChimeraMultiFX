#pragma once
#include "Effect.h"
#include <cmath>
#include <cstdint>
#include <cstring>

// ============================================================
// Router — Multi-lane parallel signal routing
// ============================================================
//
//  [Input]                                      [Output]
//
//  IN 1 ───── Lane 0: [Comp → Dist → Cab ] ──── OUT 1
//  IN 2 ───── Lane 1: [Chorus → Delay    ] ──── OUT 2
//                    (other lanes can tap an earlier lane and share outputs)
//
// Each lane picks its input source and output destination.
// Lanes are processed in order so lane-to-lane feeds work.
// ============================================================

enum class InputSource {
    In_None,    // no input
    In_1,       // hardware input 1
    In_2,       // hardware input 2
    In_Mix,     // (in1 + in2) / 2
    Lane_0,     // output of another lane
    Lane_1,
    Lane_2,
    Lane_3,
};

enum class OutputDest {
    Out_1,      // hardware output 1 only
    Out_2,      // hardware output 2 only
    Out_Both,   // both outputs
    Out_None,   // no physical output; may still feed another lane
};

class Router {
public:
    static constexpr int MAX_LANES = 4;
    static constexpr int MAX_SLOTS = 8;
    static constexpr int EXPRESSION_PEDALS = 2;
    static constexpr int MAX_EXPRESSION_ASSIGNMENTS = 32;
    static constexpr int EXPRESSION_PARAMETER_LENGTH = 24;

    struct ExpressionAssignment {
        uint8_t pedal = 0;
        uint8_t lane = 0;
        uint8_t slot = 0;
        char parameter[EXPRESSION_PARAMETER_LENGTH] = {};
    };

    struct Lane {
        Effect*      slots[MAX_SLOTS] = {};
        Effect*      enabled_slots[MAX_SLOTS] = {};
        Effect*      input_sources[MAX_SLOTS] = {};
        int          input_source_lanes[MAX_SLOTS] = {-1, -1, -1, -1, -1, -1, -1, -1};
        int          input_source_slots[MAX_SLOTS] = {-1, -1, -1, -1, -1, -1, -1, -1};
        int          count  = 0;
        int          enabled_count = 0;
        float        input_level = 1.0f;
        float        input_level_smoothed = 1.0f;
        float        level  = 1.0f;
        bool         active = false;
        InputSource  input  = InputSource::In_None;
        OutputDest   output = OutputDest::Out_None;
        int          split_slot = -1;

        float        last_out = 0.f;

        void Add(Effect* fx) {
            if (count < MAX_SLOTS) {
                if (split_slot >= 0 && count < split_slot) split_slot++;
                slots[count++] = fx;
                input_sources[count - 1] = nullptr;
                input_source_lanes[count - 1] = -1;
                input_source_slots[count - 1] = -1;
                active = true;
                RebuildEnabledSlots();
            }
        }

        void Insert(int pos, Effect* fx) {
            if (count >= MAX_SLOTS || pos > count) return;
            if (split_slot >= 0 && pos < split_slot) split_slot++;
            for (int i = count; i > pos; i--) {
                slots[i] = slots[i - 1];
                input_sources[i] = input_sources[i - 1];
            }
            slots[pos] = fx;
            input_sources[pos] = nullptr;
            input_source_lanes[pos] = -1;
            input_source_slots[pos] = -1;
            count++;
            active = true;
            RebuildEnabledSlots();
        }

        void Remove(int pos) {
            if (pos >= count) return;
            if (split_slot > 0 && pos < split_slot) split_slot--;
            for (int i = pos; i < count - 1; i++) {
                slots[i] = slots[i + 1];
                input_sources[i] = input_sources[i + 1];
            }
            slots[--count] = nullptr;
            input_sources[count] = nullptr;
            input_source_lanes[count] = -1;
            input_source_slots[count] = -1;
            if (count == 0) active = false;
            RebuildEnabledSlots();
        }

        void Swap(int a, int b) {
            if (a < count && b < count) {
                Effect* tmp = slots[a];
                slots[a] = slots[b];
                slots[b] = tmp;
                Effect* input_tmp = input_sources[a];
                input_sources[a] = input_sources[b];
                input_sources[b] = input_tmp;
                RebuildEnabledSlots();
            }
        }

        void Clear() {
            for (int i = 0; i < count; i++) {
                slots[i] = nullptr;
                input_sources[i] = nullptr;
                input_source_lanes[i] = -1;
                input_source_slots[i] = -1;
            }
            count = 0;
            enabled_count = 0;
            active = false;
            split_slot = -1;
        }

        void SetEffectEnabled(int slot, bool enabled) {
            if (slot < 0 || slot >= count) return;
            slots[slot]->SetEnabled(enabled);
            RebuildEnabledSlots();
        }

        float ProcessChain(float in) {
            float s = ProcessRange(in, 0, count);
            last_out = s * level;
            return last_out;
        }

        float ProcessRange(float in, int first, int end) {
            float s = in;
            for (int i = first; i < end; i++) s = slots[i]->Tick(s);
            return s;
        }

        void RebuildEnabledSlots() {
            enabled_count = 0;
            for (int i = 0; i < count; i++) {
                if (slots[i]->IsEnabled()) enabled_slots[enabled_count++] = slots[i];
            }
            for (int i = enabled_count; i < MAX_SLOTS; i++) enabled_slots[i] = nullptr;
        }
    };

    struct Output { float out1; float out2; };

    Router() {
        lanes[0].input = InputSource::In_1;
        lanes[0].output = OutputDest::Out_1;
        lanes[1].input = InputSource::In_2;
        lanes[1].output = OutputDest::Out_2;
    }

    static bool InputFeedsEarlierLane(int target_lane, InputSource source) {
        int source_lane = -1;
        switch (source) {
            case InputSource::Lane_0: source_lane = 0; break;
            case InputSource::Lane_1: source_lane = 1; break;
            case InputSource::Lane_2: source_lane = 2; break;
            case InputSource::Lane_3: source_lane = 3; break;
            default: return target_lane >= 0 && target_lane < MAX_LANES;
        }
        return target_lane >= 0 && target_lane < MAX_LANES
            && source_lane < target_lane;
    }

    void ApplyEffectEnabledMask(uint32_t mask) {
        for (int lane_index = 0; lane_index < MAX_LANES; lane_index++) {
            Lane& lane = lanes[lane_index];
            for (int slot = 0; slot < lane.count; slot++) {
                const int bit = lane_index * MAX_SLOTS + slot;
                lane.slots[slot]->SetEnabled((mask & (uint32_t{1} << bit)) != 0);
            }
            lane.RebuildEnabledSlots();
        }
    }

    void Init(float sample_rate) {
        input_level_smoothing_coeff_ = sample_rate > 0.0f
            ? 1.0f - expf(-1.0f / (sample_rate * 0.02f))
            : 1.0f;
        expression_smoothing_coeff_ = sample_rate > 0.0f
            ? 1.0f - expf(-1.0f / (sample_rate * 0.01f))
            : 1.0f;
        for (int r = 0; r < MAX_LANES; r++) {
            for (int i = 0; i < lanes[r].count; i++) {
                lanes[r].slots[i]->Init(sample_rate);
            }
                lanes[r].RebuildEnabledSlots();
        }
    }

    bool SetExpressionCalibration(int pedal, float heel, float toe) {
        if (pedal < 0 || pedal >= EXPRESSION_PEDALS || !std::isfinite(heel)
            || !std::isfinite(toe) || heel < 0.0f || heel > 1.0f
            || toe < 0.0f || toe > 1.0f || fabsf(toe - heel) < 0.015f) return false;
        expression_heel_[pedal] = heel;
        expression_toe_[pedal] = toe;
        expression_calibrated_[pedal] = true;
        return true;
    }

    bool ClearExpressionCalibration(int pedal) {
        if (pedal < 0 || pedal >= EXPRESSION_PEDALS) return false;
        expression_heel_[pedal] = 0.0f;
        expression_toe_[pedal] = 1.0f;
        expression_calibrated_[pedal] = false;
        return true;
    }

    bool IsExpressionCalibrated(int pedal) const {
        return pedal >= 0 && pedal < EXPRESSION_PEDALS && expression_calibrated_[pedal];
    }

    float ExpressionHeel(int pedal) const {
        return pedal >= 0 && pedal < EXPRESSION_PEDALS ? expression_heel_[pedal] : 0.0f;
    }

    float ExpressionToe(int pedal) const {
        return pedal >= 0 && pedal < EXPRESSION_PEDALS ? expression_toe_[pedal] : 1.0f;
    }

    bool ClearExpressionAssignments() {
        expression_assignment_count_ = 0;
        return true;
    }

    bool AssignExpression(int pedal, int lane, int slot, const char* parameter) {
        if (pedal < 0 || pedal >= EXPRESSION_PEDALS || !ValidEffectAddress(lane, slot)
            || !IsContinuousParameter(lanes[lane].slots[slot], parameter)) return false;
        for (int index = 0; index < expression_assignment_count_; ++index) {
            ExpressionAssignment& assignment = expression_assignments_[index];
            if (assignment.lane == lane && assignment.slot == slot
                && strcmp(assignment.parameter, parameter) == 0) {
                assignment.pedal = static_cast<uint8_t>(pedal);
                return true;
            }
        }
        if (expression_assignment_count_ >= MAX_EXPRESSION_ASSIGNMENTS
            || !parameter || strlen(parameter) >= EXPRESSION_PARAMETER_LENGTH) return false;
        ExpressionAssignment& assignment = expression_assignments_[expression_assignment_count_++];
        assignment.pedal = static_cast<uint8_t>(pedal);
        assignment.lane = static_cast<uint8_t>(lane);
        assignment.slot = static_cast<uint8_t>(slot);
        strncpy(assignment.parameter, parameter, sizeof(assignment.parameter) - 1);
        assignment.parameter[sizeof(assignment.parameter) - 1] = '\0';
        return true;
    }

    bool UnassignExpression(int pedal, int lane, int slot, const char* parameter) {
        if (pedal < 0 || pedal >= EXPRESSION_PEDALS || lane < 0 || lane >= MAX_LANES
            || slot < 0 || slot >= MAX_SLOTS || !parameter) return false;
        for (int index = 0; index < expression_assignment_count_; ++index) {
            const ExpressionAssignment& assignment = expression_assignments_[index];
            if (assignment.pedal != pedal || assignment.lane != lane || assignment.slot != slot
                || strcmp(assignment.parameter, parameter) != 0) continue;
            for (int move = index; move < expression_assignment_count_ - 1; ++move) {
                expression_assignments_[move] = expression_assignments_[move + 1];
            }
            expression_assignments_[--expression_assignment_count_] = {};
            return true;
        }
        // DELETE is idempotent: persisted targets can be temporarily absent
        // while a preset is being rebuilt or an effect is being moved.
        return true;
    }

    int ExpressionAssignmentCount() const { return expression_assignment_count_; }

    bool ExpressionAssignmentAt(int index, ExpressionAssignment& assignment) const {
        if (index < 0 || index >= expression_assignment_count_) return false;
        assignment = expression_assignments_[index];
        return true;
    }

    void UpdateExpressionControls(float raw1, float raw2, size_t block_size) {
        if (expression_assignment_count_ == 0) return;
        const float raw[EXPRESSION_PEDALS] = {Clamp01(raw1), Clamp01(raw2)};
        const float smoothing = block_size > 0
            ? 1.0f - powf(1.0f - expression_smoothing_coeff_, static_cast<float>(block_size))
            : 1.0f;
        float positions[EXPRESSION_PEDALS];
        for (int pedal = 0; pedal < EXPRESSION_PEDALS; ++pedal) {
            const float heel = expression_calibrated_[pedal] ? expression_heel_[pedal] : 0.0f;
            const float toe = expression_calibrated_[pedal] ? expression_toe_[pedal] : 1.0f;
            const float target = Clamp01((raw[pedal] - heel) / (toe - heel));
            if (!expression_position_initialized_[pedal]) {
                expression_position_smoothed_[pedal] = target;
                expression_position_initialized_[pedal] = true;
            } else {
                expression_position_smoothed_[pedal] += smoothing
                    * (target - expression_position_smoothed_[pedal]);
            }
            positions[pedal] = expression_position_smoothed_[pedal];
        }

        for (int index = 0; index < expression_assignment_count_; ++index) {
            const ExpressionAssignment& assignment = expression_assignments_[index];
            if (!ValidEffectAddress(assignment.lane, assignment.slot)) continue;
            Effect* effect = lanes[assignment.lane].slots[assignment.slot];
            EffectParamInfo info;
            if (!FindContinuousParameter(effect, assignment.parameter, info)) continue;
            const float position = positions[assignment.pedal];
            float value;
            if (strcmp(info.scale, "log") == 0 && info.min > 0.0f) {
                value = info.min * powf(info.max / info.min, position);
            } else if (strcmp(info.scale, "log") == 0) {
                constexpr float log_curve = 4.0f;
                const float curved = expm1f(position * log_curve) / expm1f(log_curve);
                value = info.min + (info.max - info.min) * curved;
            } else {
                value = info.min + (info.max - info.min) * position;
            }
            if (info.step > 0.0f) value = info.min + roundf((value - info.min) / info.step) * info.step;
            if (value < info.min) value = info.min;
            if (value > info.max) value = info.max;
            effect->SetParam(assignment.parameter, value);
        }
    }

    void SetTempo(float bpm, bool restart_phase) {
        for (int lane = 0; lane < MAX_LANES; lane++) {
            for (int slot = 0; slot < lanes[lane].count; slot++) {
                lanes[lane].slots[slot]->SetTempo(bpm, restart_phase);
            }
        }
    }

    Output Process(float in1, float in2) {
        float out1 = 0.f, out2 = 0.f;
        float effect_outputs[MAX_LANES][MAX_SLOTS] = {};

        for (int r = 0; r < MAX_LANES; r++) {
            Lane& lane = lanes[r];
            if ((r % 2) == 0 && r + 1 < MAX_LANES && lane.split_slot >= 0) {
                Lane& branch = lanes[r + 1];
                const bool main_needed = lane.active || lane.output != OutputDest::Out_None || IsUsedAsInput(r);
                const bool branch_needed = branch.active || branch.output != OutputDest::Out_None || IsUsedAsInput(r + 1);
                if (!main_needed && !branch_needed) {
                    lane.last_out = 0.0f;
                    branch.last_out = 0.0f;
                    r++;
                    continue;
                }

                const float input = ApplyInputLevel(lane, ResolveInput(r, in1, in2));
                const float shared = ProcessRange(r, 0, lane.split_slot, input, effect_outputs);
                const float main = ProcessRange(r, lane.split_slot, lane.count, shared, effect_outputs) * lane.level;
                const float branch_input = ApplyInputLevel(branch, shared);
                const float side = ProcessRange(r + 1, 0, branch.count, branch_input, effect_outputs) * branch.level;
                lane.last_out = main;
                branch.last_out = side;
                AccumulateOutput(main, lane.output, out1, out2);
                AccumulateOutput(side, branch.output, out1, out2);
                r++;
                continue;
            }

            if (!lane.active && lane.output == OutputDest::Out_None && !IsUsedAsInput(r)) {
                lane.last_out = 0.0f;
                continue;
            }

            float feed = ApplyInputLevel(lane, ResolveInput(r, in1, in2));
            float s = ProcessRange(r, 0, lane.count, feed, effect_outputs) * lane.level;
            lane.last_out = s;

            AccumulateOutput(s, lane.output, out1, out2);
        }

        return {out1, out2};
    }

    void MoveEffect(int from_lane, int from_slot, int to_lane, int to_slot) {
        Effect* fx = lanes[from_lane].slots[from_slot];
        Effect* input_source = lanes[from_lane].input_sources[from_slot];
        lanes[from_lane].Remove(from_slot);
        lanes[to_lane].Insert(to_slot, fx);
        lanes[to_lane].input_sources[to_slot] = input_source;
        RefreshConnectionAddresses();
    }

    bool ConnectEffects(int source_lane, int source_slot, int target_lane, int target_slot) {
        if (!ValidEffectAddress(source_lane, source_slot) || !ValidEffectAddress(target_lane, target_slot)) return false;
        if (!FeedsForward(source_lane, source_slot, target_lane, target_slot)) return false;
        lanes[target_lane].input_sources[target_slot] = lanes[source_lane].slots[source_slot];
        RefreshConnectionAddresses();
        return true;
    }

    bool DisconnectEffect(int target_lane, int target_slot) {
        if (!ValidEffectAddress(target_lane, target_slot)) return false;
        lanes[target_lane].input_sources[target_slot] = nullptr;
        lanes[target_lane].input_source_lanes[target_slot] = -1;
        lanes[target_lane].input_source_slots[target_slot] = -1;
        return true;
    }

    void RefreshConnectionAddresses() {
        for (int target_lane = 0; target_lane < MAX_LANES; target_lane++) {
            Lane& lane = lanes[target_lane];
            for (int target_slot = 0; target_slot < lane.count; target_slot++) {
                Effect* source = lane.input_sources[target_slot];
                if (!source) {
                    lane.input_source_lanes[target_slot] = -1;
                    lane.input_source_slots[target_slot] = -1;
                    continue;
                }
                bool found = false;
                for (int source_lane = 0; source_lane < MAX_LANES && !found; source_lane++) {
                    for (int source_slot = 0; source_slot < lanes[source_lane].count; source_slot++) {
                        if (lanes[source_lane].slots[source_slot] != source) continue;
                        if (!FeedsForward(source_lane, source_slot, target_lane, target_slot)) {
                            lane.input_sources[target_slot] = nullptr;
                            lane.input_source_lanes[target_slot] = -1;
                            lane.input_source_slots[target_slot] = -1;
                        } else {
                            lane.input_source_lanes[target_slot] = source_lane;
                            lane.input_source_slots[target_slot] = source_slot;
                        }
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    lane.input_sources[target_slot] = nullptr;
                    lane.input_source_lanes[target_slot] = -1;
                    lane.input_source_slots[target_slot] = -1;
                }
            }
        }
    }

    Lane lanes[MAX_LANES];

private:
    float input_level_smoothing_coeff_ = 0.001f;
    float expression_smoothing_coeff_ = 0.01f;
    float expression_heel_[EXPRESSION_PEDALS] = {0.0f, 0.0f};
    float expression_toe_[EXPRESSION_PEDALS] = {1.0f, 1.0f};
    float expression_position_smoothed_[EXPRESSION_PEDALS] = {};
    bool expression_calibrated_[EXPRESSION_PEDALS] = {};
    bool expression_position_initialized_[EXPRESSION_PEDALS] = {};
    ExpressionAssignment expression_assignments_[MAX_EXPRESSION_ASSIGNMENTS] = {};
    int expression_assignment_count_ = 0;

    static float Clamp01(float value) {
        if (!std::isfinite(value)) return 0.0f;
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    }

    static bool FindContinuousParameter(Effect* effect, const char* name, EffectParamInfo& info) {
        if (!effect || !name) return false;
        for (int index = 0; index < effect->GetParamCount(); ++index) {
            if (effect->GetParamInfo(index, info) && strcmp(info.name, name) == 0) {
                return info.kind && strcmp(info.kind, "float") == 0 && info.max > info.min;
            }
        }
        return false;
    }

    static bool IsContinuousParameter(Effect* effect, const char* name) {
        EffectParamInfo info;
        return FindContinuousParameter(effect, name, info);
    }

    float ApplyInputLevel(Lane& lane, float signal) {
        lane.input_level_smoothed += input_level_smoothing_coeff_
            * (lane.input_level - lane.input_level_smoothed);
        return signal * lane.input_level_smoothed;
    }

    bool ValidEffectAddress(int lane, int slot) const {
        return lane >= 0 && lane < MAX_LANES && slot >= 0 && slot < lanes[lane].count;
    }

    static bool FeedsForward(int source_lane, int source_slot, int target_lane, int target_slot) {
        return source_lane < target_lane || (source_lane == target_lane && source_slot < target_slot);
    }

    float ProcessRange(int lane_index, int first, int end, float input,
                       float (&effect_outputs)[MAX_LANES][MAX_SLOTS]) {
        Lane& lane = lanes[lane_index];
        float signal = input;
        for (int slot = first; slot < end; slot++) {
            // Connections are restricted to earlier lane/slot positions, so a
            // patched source has already written its output for this sample.
            const int source_lane = lane.input_source_lanes[slot];
            const int source_slot = lane.input_source_slots[slot];
            if (source_lane >= 0 && source_lane < MAX_LANES
                && source_slot >= 0 && source_slot < MAX_SLOTS) {
                signal = effect_outputs[source_lane][source_slot];
            }
            signal = lane.slots[slot]->Tick(signal);
            effect_outputs[lane_index][slot] = signal;
        }
        return end > first ? signal : input;
    }

    static void AccumulateOutput(float signal, OutputDest destination, float& out1, float& out2) {
        switch (destination) {
            case OutputDest::Out_1: out1 += signal; break;
            case OutputDest::Out_2: out2 += signal; break;
            case OutputDest::Out_Both: out1 += signal; out2 += signal; break;
            case OutputDest::Out_None: break;
        }
    }

    bool IsUsedAsInput(int lane_idx) const {
        const InputSource source = static_cast<InputSource>(
            static_cast<int>(InputSource::Lane_0) + lane_idx);
        for (int consumer = 0; consumer < MAX_LANES; consumer++) {
            // A split Path B receives its paired Path A signal, so its stored
            // standalone input route is dormant until the pair is unsplit.
            if ((consumer % 2) == 1 && lanes[consumer - 1].split_slot >= 0) continue;
            if (lanes[consumer].input == source) return true;
        }
        return false;
    }

    float ResolveInput(int lane_idx, float in1, float in2) {
        switch (lanes[lane_idx].input) {
            case InputSource::In_None: return 0.0f;
            case InputSource::In_1:   return in1;
            case InputSource::In_2:   return in2;
            case InputSource::In_Mix: return (in1 + in2) * 0.5f;
            case InputSource::Lane_0: return lanes[0].last_out;
            case InputSource::Lane_1: return lanes[1].last_out;
            case InputSource::Lane_2: return lanes[2].last_out;
            case InputSource::Lane_3: return lanes[3].last_out;
            default:                  return in1;
        }
    }
};
