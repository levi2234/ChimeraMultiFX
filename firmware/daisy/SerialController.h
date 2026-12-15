#pragma once
#include "daisy_seed.h"
#include "util/scopedirqblocker.h"
#include "util/CpuLoadMeter.h"
#include "Router.h"
#include "include/core/SerialTransport.h"
#include "include/core/EffectRegistry.h"
#include "include/core/SerialResponseBuilder.h"
#include "include/core/TempoClock.h"
#include "include/core/ThreeTrackLooper.h"

#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cmath>
#include <cctype>

// =============================================================================
// SerialController — Human-readable UART command interface
// =============================================================================
//
// Commands:
//   add <lane> <effect>                      → append effect to lane
//   insert <lane> <slot> <effect>            → insert at position
//   remove <lane> <slot>                     → delete effect
//   swap <lane> <slotA> <slotB>              → swap two effects
//   move <from_lane> <from_slot> <to_lane> <to_slot>
//   set <lane> <slot> <param> <value>        → set effect parameter
//   get <lane> <slot> <param>                → read effect parameter
//   toggle <lane> <slot> enabled             → toggle effect bypass state
//   toggle <lane> <slot> param <name>        → toggle a binary parameter
//   bypass <lane> <slot> <0|1>               → enable/disable effect
//   states <hex-mask>                         → apply all pedal bypass states together
//   clear <lane>                             → remove all effects
//   route <lane> <input> <output>            → set lane I/O
//   split <lane> <slot>                      → split Path A into its paired Path B
//   unsplit <lane>                            → remove the paired split
//   connect <sl> <ss> <tl> <ts>              → patch one effect output to a later input
//   disconnect <lane> <slot>                 → restore an effect's serial input
//   input_level <lane> <value>               → set level before lane effects
//   level <lane> <value>                     → set level after lane effects
//   params <lane> <slot>                     → list effect's param names
//   telemetry <lane> <slot>                  → read effect live telemetry
//   status                                   → full router state as JSON
//   info                                     → system capabilities as JSON
//   effect <effect>                          → effect parameter metadata as JSON
//   tempo [tap|set <bpm>]                    → read or update the global tempo
//   looper [status|trigger <track>|clear <track>]
//   ping                                     → protocol/link test
//   dfu                                      → reboot into Daisy QSPI DFU bootloader
//   reset                                    → software-reset the Daisy Seed
//   setpin <pin> <0|1>                       → set GPIO pin high/low
//
// Effect names are provided dynamically by EffectRegistry through the info command.
// Input names:  none, in1, in2, mix, lane0, lane1, lane2, lane3
// Output names: out1, out2, both, none
//
// =============================================================================

class SerialController {
public:
    static constexpr size_t UART_RX_DMA_BUFFER_LEN = 256;
    static constexpr size_t USB_RX_QUEUE_LEN = 512;

    void Init(Router* router,
              TempoClock* tempo,
              float sample_rate,
              daisy::UsbHandle* usb = nullptr,
              daisy::UartHandler* uart = nullptr,
              ThreeTrackLooper* looper = nullptr) {
        router_ = router;
        tempo_ = tempo;
          looper_ = looper;
        sample_rate_ = sample_rate;
        usb_ = usb;
        uart_ = uart;
        transport_.Init(usb, uart);
        ResetFrame(direct_frame_);
        ResetFrame(usb_frame_);
        ResetFrame(uart_frame_);
    }

    // Direct callers retain the legacy behavior of replying on every transport.
    void Feed(char c) {
        FeedFrame(c, direct_frame_, SerialTransport::ReplyTarget::Both);
    }

    void ProcessPendingActions() {
        if (dfu_requested_) {
            dfu_requested_ = false;
            daisy::System::Delay(250);
            daisy::System::ResetToBootloader(
                daisy::System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
        }
    }

    void ProcessPendingUart() {
        const bool receive_restarted = transport_.MaintainUartReceive();
        const bool receive_overflowed = transport_.TakeRxOverflow();
        if (receive_restarted || receive_overflowed) ResetFrame(uart_frame_);
        if (receive_overflowed) framing_error_count_++;
        transport_.ProcessPending(HandleUartByte, this);
    }

    void QueueUartBytes(const uint8_t* data, size_t size) {
        transport_.QueueUartBytes(data, size);
    }

    void QueueUsbBytes(const uint8_t* data, size_t size) {
        for (size_t i = 0; i < size; i++) {
            const uint16_t next = static_cast<uint16_t>((usb_rx_head_ + 1) % USB_RX_QUEUE_LEN);
            if (next == usb_rx_tail_) {
                usb_rx_overflowed_ = true;
                continue;
            }
            usb_rx_queue_[usb_rx_head_] = data[i];
            usb_rx_head_ = next;
        }
    }

    void ProcessPendingUsb() {
        if (usb_rx_overflowed_) {
            usb_rx_tail_ = usb_rx_head_;
            usb_rx_overflowed_ = false;
            framing_error_count_++;
            ResetFrame(usb_frame_);
        }
        while (usb_rx_tail_ != usb_rx_head_) {
            const char byte = static_cast<char>(usb_rx_queue_[usb_rx_tail_]);
            usb_rx_tail_ = static_cast<uint16_t>((usb_rx_tail_ + 1) % USB_RX_QUEUE_LEN);
            FeedFrame(byte, usb_frame_, SerialTransport::ReplyTarget::Usb);
        }
    }

    void StartUartDmaReceive(uint8_t* buffer,
                             size_t size,
                             daisy::UartHandler::CircularRxCallbackFunctionPtr callback,
                             void* context) {
        transport_.StartUartDmaReceive(buffer, size, callback, context);
    }

    using StorageRefreshCallback = void (*)();
    using StorageFormatCallback = void (*)();
    using ExpressionReadCallback = float (*)(uint8_t);

    void SetExpressionReadCallback(ExpressionReadCallback callback) {
        expression_read_callback_ = callback;
    }

    void SetStorageRefreshCallback(StorageRefreshCallback callback) {
        storage_refresh_callback_ = callback;
    }

    void SetStorageFormatCallback(StorageFormatCallback callback) {
        storage_format_callback_ = callback;
    }

    void SetStorageStatus(bool mounted,
                          bool readable,
                          bool writable,
                          uint64_t total_bytes,
                          uint64_t used_bytes,
                          const char* filesystem,
                          const char* last_error) {
        storage_mounted_ = mounted;
        storage_readable_ = readable;
        storage_writable_ = writable;
        storage_total_bytes_ = total_bytes;
        storage_used_bytes_ = used_bytes;
        storage_filesystem_ = filesystem ? filesystem : "unknown";
        storage_last_error_ = last_error ? last_error : "unknown";
    }

    void BeginAudioCallback(size_t samples) {
        if (samples == 0 || sample_rate_ <= 0.0f) return;
        const uint32_t now = daisy::System::GetNow();
        if (audio_rate_window_started_ms_ == 0) audio_rate_window_started_ms_ = now;
        audio_rate_window_samples_ += static_cast<uint32_t>(samples);
        const uint32_t elapsed_ms = now - audio_rate_window_started_ms_;
        if (elapsed_ms >= 1000) {
            audio_rate_hz_hundredths_ = static_cast<uint32_t>(
                static_cast<uint64_t>(audio_rate_window_samples_) * 100000u / elapsed_ms);
            audio_rate_window_samples_ = 0;
            audio_rate_window_started_ms_ = now;
        }
        if (!cpu_load_meter_initialized_) {
            cpu_load_meter_.Init(sample_rate_, static_cast<int>(samples));
            cpu_load_meter_initialized_ = true;
        }
        cpu_load_meter_.OnBlockStart();
    }

    void RecordAudioCallback() {
        if (!cpu_load_meter_initialized_) return;

        cpu_load_meter_.OnBlockEnd();
        const float cpu_usage = cpu_load_meter_.GetAvgCpuLoad() * 100.0f;
        if (!std::isfinite(cpu_usage) || cpu_usage < 0.0f) {
            audio_cpu_usage_hundredths_ = 0;
            return;
        }

        const float rounded_hundredths = (cpu_usage * 100.0f) + 0.5f;
        if (rounded_hundredths >= 4294967295.0f) {
            audio_cpu_usage_hundredths_ = 0xffffffffu;
        } else {
            audio_cpu_usage_hundredths_ = static_cast<uint32_t>(rounded_hundredths);
        }
    }

private:
    static constexpr int MAX_CMD_LEN = 160;
    static constexpr int MAX_TOKENS  = 8;
    static constexpr int TX_BUF_LEN  = 256;
    static constexpr int JSON_BUF_LEN = 32768;
    static constexpr int REQUEST_ID_LEN = 9;
    static constexpr int RESPONSE_PREFIX_LEN = REQUEST_ID_LEN + 1;

    struct FrameState {
        char buffer[MAX_CMD_LEN] = {};
        int position = 0;
        bool discarding = false;
    };

    Router* router_ = nullptr;
    TempoClock* tempo_ = nullptr;
    ThreeTrackLooper* looper_ = nullptr;
    float   sample_rate_ = 48000.f;
    daisy::UsbHandle* usb_ = nullptr;
    daisy::UartHandler* uart_ = nullptr;
    FrameState direct_frame_;
    FrameState usb_frame_;
    FrameState uart_frame_;
    char    tx_buf_[TX_BUF_LEN + RESPONSE_PREFIX_LEN] = {};
    char    json_buf_[JSON_BUF_LEN + RESPONSE_PREFIX_LEN] = {};
    char    response_prefix_[REQUEST_ID_LEN + 1] = {};
    SerialTransport::ReplyTarget reply_target_ = SerialTransport::ReplyTarget::Both;
    uint32_t framing_error_count_ = 0;
    volatile bool dfu_requested_ = false;
    volatile uint32_t audio_cpu_usage_hundredths_ = 0;
    volatile uint32_t audio_rate_hz_hundredths_ = 0;
    uint32_t audio_rate_window_started_ms_ = 0;
    uint32_t audio_rate_window_samples_ = 0;
    uint8_t usb_rx_queue_[USB_RX_QUEUE_LEN] = {};
    volatile uint16_t usb_rx_head_ = 0;
    volatile uint16_t usb_rx_tail_ = 0;
    volatile bool usb_rx_overflowed_ = false;
    daisy::CpuLoadMeter cpu_load_meter_;
    bool cpu_load_meter_initialized_ = false;
    bool storage_mounted_ = false;
    ExpressionReadCallback expression_read_callback_ = nullptr;
    bool storage_readable_ = false;
    bool storage_writable_ = false;
    uint64_t storage_total_bytes_ = 0;
    uint64_t storage_used_bytes_ = 0;
    const char* storage_filesystem_ = "unknown";
    const char* storage_last_error_ = "not_initialized";
    StorageRefreshCallback storage_refresh_callback_ = nullptr;
    StorageFormatCallback storage_format_callback_ = nullptr;
    SerialTransport transport_;

    // ─── Command Dispatch ────────────────────────────────────────────────────
    void ResetFrame(FrameState& frame) {
        frame.position = 0;
        frame.discarding = false;
    }

    void FeedFrame(char c, FrameState& frame, SerialTransport::ReplyTarget target) {
        if (c == '\n' || c == '\r') {
            if (frame.discarding) {
                ResetFrame(frame);
            } else if (frame.position > 0) {
                frame.buffer[frame.position] = '\0';
                Execute(frame.buffer, target);
                frame.position = 0;
            }
        } else if (frame.discarding) {
            return;
        } else if (frame.position < MAX_CMD_LEN - 1) {
            frame.buffer[frame.position++] = c;
        } else {
            framing_error_count_++;
            frame.discarding = true;
            frame.position = 0;
        }
    }

    void Execute(char* cmd, SerialTransport::ReplyTarget target) {
        reply_target_ = target;
        response_prefix_[0] = '\0';
        if (strlen(cmd) > static_cast<size_t>(REQUEST_ID_LEN)
            && cmd[0] == '@' && cmd[REQUEST_ID_LEN] == ' ') {
            bool valid_request_id = true;
            for (int i = 1; i < REQUEST_ID_LEN; i++) {
                if (!std::isxdigit(static_cast<unsigned char>(cmd[i]))) {
                    valid_request_id = false;
                    break;
                }
            }
            if (valid_request_id) {
                memcpy(response_prefix_, cmd, REQUEST_ID_LEN);
                response_prefix_[REQUEST_ID_LEN] = '\0';
                cmd += REQUEST_ID_LEN + 1;
            }
        }

        char* tokens[MAX_TOKENS] = {};
        int n = Tokenize(cmd, tokens, MAX_TOKENS);
        if (n == 0) return;

        if      (strcmp(tokens[0], "add") == 0)    CmdAdd(tokens, n);
        else if (strcmp(tokens[0], "insert") == 0) CmdInsert(tokens, n);
        else if (strcmp(tokens[0], "remove") == 0) CmdRemove(tokens, n);
        else if (strcmp(tokens[0], "swap") == 0)   CmdSwap(tokens, n);
        else if (strcmp(tokens[0], "move") == 0)   CmdMove(tokens, n);
        else if (strcmp(tokens[0], "set") == 0)    CmdSet(tokens, n);
        else if (strcmp(tokens[0], "get") == 0)    CmdGet(tokens, n);
        else if (strcmp(tokens[0], "validate") == 0) CmdValidate(tokens, n);
        else if (strcmp(tokens[0], "toggle") == 0) CmdToggle(tokens, n);
        else if (strcmp(tokens[0], "bypass") == 0) CmdBypass(tokens, n);
        else if (strcmp(tokens[0], "states") == 0) CmdStates(tokens, n);
        else if (strcmp(tokens[0], "clear") == 0)  CmdClear(tokens, n);
        else if (strcmp(tokens[0], "route") == 0)  CmdRoute(tokens, n);
        else if (strcmp(tokens[0], "split") == 0)  CmdSplit(tokens, n);
        else if (strcmp(tokens[0], "unsplit") == 0) CmdUnsplit(tokens, n);
        else if (strcmp(tokens[0], "connect") == 0) CmdConnect(tokens, n);
        else if (strcmp(tokens[0], "disconnect") == 0) CmdDisconnect(tokens, n);
        else if (strcmp(tokens[0], "level") == 0)  CmdLevel(tokens, n);
        else if (strcmp(tokens[0], "input_level") == 0) CmdInputLevel(tokens, n);
        else if (strcmp(tokens[0], "params") == 0) CmdParams(tokens, n);
        else if (strcmp(tokens[0], "telemetry") == 0) CmdTelemetry(tokens, n);
        else if (strcmp(tokens[0], "status") == 0) CmdStatus(tokens, n);
        else if (strcmp(tokens[0], "info") == 0)   CmdInfo();
        else if (strcmp(tokens[0], "effect") == 0) CmdEffectInfo(tokens, n);
        else if (strcmp(tokens[0], "ping") == 0)   CmdPing();
        else if (strcmp(tokens[0], "uartdiag") == 0) CmdUartDiag();
        else if (strcmp(tokens[0], "uartrestart") == 0) CmdUartRestart();
        else if (strcmp(tokens[0], "dfu") == 0)    CmdDfu();
        else if (strcmp(tokens[0], "setpin") == 0)  CmdSetPin(tokens, n);
        else if (strcmp(tokens[0], "getpin") == 0)  CmdGetPin(tokens, n);
        else if (strcmp(tokens[0], "cpu_usage") == 0)  CmdCpuUsage();
        else if (strcmp(tokens[0], "audio_rate") == 0) CmdAudioRate();
        else if (strcmp(tokens[0], "expression") == 0) CmdExpression(tokens, n);
        else if (strcmp(tokens[0], "tempo") == 0) CmdTempo(tokens, n);
        else if (strcmp(tokens[0], "looper") == 0) CmdLooper(tokens, n);
        else if (strcmp(tokens[0], "storage") == 0) CmdStorage(tokens, n);
        else if (strcmp(tokens[0], "reset") == 0)  CmdReset();
        else Reply("ERR unknown command\n");
    }

    static void HandleUartByte(char byte, void* context) {
        if (context) {
            SerialController* controller = static_cast<SerialController*>(context);
            controller->FeedFrame(
                byte, controller->uart_frame_, SerialTransport::ReplyTarget::Uart);
        }
    }

    // ─── add <lane> <effect> ─────────────────────────────────────────────────
    void CmdAdd(char** t, int n) {
        if (n < 3) { Reply("ERR usage: add <lane> <effect>\n"); return; }
        int lane = atoi(t[1]);
        if (!ValidLane(lane)) return;

        if (router_->lanes[lane].count >= Router::MAX_SLOTS) {
            Reply("ERR lane full\n");
            return;
        }
        Effect* fx = CreateFromName(t[2]);
        if (!fx) { Reply("ERR unknown effect: %s\n", t[2]); return; }

        int slot = 0;
        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].Add(fx);
            slot = router_->lanes[lane].count - 1;
        }
        Reply("OK added %s to lane %d slot %d\n", t[2], lane, slot);
    }

    void CmdReset() {
        daisy::System::Delay(10);
        HAL_NVIC_SystemReset();
    }

    // ─── insert <lane> <slot> <effect> ───────────────────────────────────────
    void CmdInsert(char** t, int n) {
        if (n < 4) { Reply("ERR usage: insert <lane> <slot> <effect>\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane)) return;
        if (slot < 0 || slot > router_->lanes[lane].count) {
            Reply("ERR invalid slot\n");
            return;
        }
        if (router_->lanes[lane].count >= Router::MAX_SLOTS) {
            Reply("ERR lane full\n");
            return;
        }

        Effect* fx = CreateFromName(t[3]);
        if (!fx) { Reply("ERR unknown effect: %s\n", t[3]); return; }

        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].Insert(slot, fx);
            router_->RefreshConnectionAddresses();
        }
        Reply("OK inserted %s at lane %d slot %d\n", t[3], lane, slot);
    }

    // ─── remove <lane> <slot> ────────────────────────────────────────────────
    void CmdRemove(char** t, int n) {
        if (n < 3) { Reply("ERR usage: remove <lane> <slot>\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane)) return;
        if (!ValidSlot(lane, slot)) return;

        Effect* removed = nullptr;
        {
            daisy::ScopedIrqBlocker block;
            removed = router_->lanes[lane].slots[slot];
            router_->lanes[lane].Remove(slot);
            router_->RefreshConnectionAddresses();
        }
        delete removed;
        Reply("OK removed lane %d slot %d\n", lane, slot);
    }

    // ─── swap <lane> <slotA> <slotB> ────────────────────────────────────────
    void CmdSwap(char** t, int n) {
        if (n < 4) { Reply("ERR usage: swap <lane> <slotA> <slotB>\n"); return; }
        int lane = atoi(t[1]);
        int a = atoi(t[2]);
        int b = atoi(t[3]);
        if (!ValidLane(lane)) return;
        if (!ValidSlot(lane, a) || !ValidSlot(lane, b)) return;

        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].Swap(a, b);
            router_->RefreshConnectionAddresses();
        }
        Reply("OK swapped lane %d slots %d <-> %d\n", lane, a, b);
    }

    // ─── move <from_lane> <from_slot> <to_lane> <to_slot> ───────────────────
    void CmdMove(char** t, int n) {
        if (n < 5) { Reply("ERR usage: move <from_lane> <from_slot> <to_lane> <to_slot>\n"); return; }
        int fl = atoi(t[1]), fs = atoi(t[2]);
        int tl = atoi(t[3]), ts = atoi(t[4]);
        if (!ValidLane(fl) || !ValidLane(tl)) return;
        if (!ValidSlot(fl, fs)) return;
        const bool same_lane = fl == tl;
        const int destination_count = router_->lanes[tl].count - (same_lane ? 1 : 0);
        if (ts < 0 || ts > destination_count
            || (!same_lane && router_->lanes[tl].count >= Router::MAX_SLOTS)) {
            Reply("ERR invalid destination slot\n");
            return;
        }

        {
            daisy::ScopedIrqBlocker block;
            router_->MoveEffect(fl, fs, tl, ts);
        }
        Reply("OK moved %d:%d -> %d:%d\n", fl, fs, tl, ts);
    }    // ─── set <lane> <slot> <param> <value> ───────────────────────────────────
    void CmdSet(char** t, int n) {
        if (n < 5) { Reply("ERR usage: set <lane> <slot> <param> <value>\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane) || !ValidSlot(lane, slot)) return;

        Effect* fx = router_->lanes[lane].slots[slot];

        // Check if value is a boolean string
        if (IsBoolStr(t[4])) {
            bool val = ParseBool(t[4]);
            {
                daisy::ScopedIrqBlocker block;
                fx->SetBoolParam(t[3], val);
            }
            Reply("OK %s = %s\n", t[3], val ? "true" : "false");
        } else {
            float val = static_cast<float>(atof(t[4]));
            {
                daisy::ScopedIrqBlocker block;
                fx->SetParam(t[3], val);
            }
            ReplyFloat("OK %s = ", t[3], val, 4, "\n");
        }
    }

    // ─── get <lane> <slot> <param> ───────────────────────────────────────────
    void CmdGet(char** t, int n) {
        if (n < 4) { Reply("ERR usage: get <lane> <slot> <param>\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane) || !ValidSlot(lane, slot)) return;
        float val = router_->lanes[lane].slots[slot]->GetParam(t[3]);
        ReplyFloat("VAL %s = ", t[3], val, 4, "\n");
    }

    bool BinaryParamInfo(Effect* fx, const char* name, EffectParamInfo& info) {
        for (int index = 0; index < fx->GetParamCount(); index++) {
            if (fx->GetParamInfo(index, info) && strcmp(info.name, name) == 0) {
                return (strcmp(info.kind, "toggle") == 0 || strcmp(info.kind, "switch") == 0)
                    && info.max > info.min && info.step >= info.max - info.min;
            }
        }
        return false;
    }

    bool ContinuousParamInfo(Effect* fx, const char* name, EffectParamInfo& info) {
        if (!fx || !name) return false;
        for (int index = 0; index < fx->GetParamCount(); ++index) {
            if (fx->GetParamInfo(index, info) && strcmp(info.name, name) == 0) {
                return info.kind && strcmp(info.kind, "float") == 0 && info.max > info.min;
            }
        }
        return false;
    }

    void CmdValidate(char** t, int n) {
        if (n < 4) { Reply("ERR usage: validate <lane> <slot> enabled|param [name]\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane) || !ValidSlot(lane, slot)) return;
        if (strcmp(t[3], "enabled") == 0) { Reply("OK valid action\n"); return; }
        if (strcmp(t[3], "expression") == 0 && n >= 5) {
            EffectParamInfo info;
            if (!ContinuousParamInfo(router_->lanes[lane].slots[slot], t[4], info)) {
                Reply("ERR parameter is not continuous: %s\n", t[4]);
                return;
            }
            Reply("OK valid expression parameter\n");
            return;
        }
        if (strcmp(t[3], "param") != 0 || n < 5) {
            Reply("ERR usage: validate <lane> <slot> enabled|param [name]\n");
            return;
        }
        EffectParamInfo info;
        if (!BinaryParamInfo(router_->lanes[lane].slots[slot], t[4], info)) {
            Reply("ERR parameter is not binary: %s\n", t[4]);
            return;
        }
        Reply("OK valid action\n");
    }

    void CmdToggle(char** t, int n) {
        if (n < 4) { Reply("ERR usage: toggle <lane> <slot> enabled|param [name]\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane) || !ValidSlot(lane, slot)) return;

        Effect* fx = router_->lanes[lane].slots[slot];
        if (strcmp(t[3], "enabled") == 0) {
            const bool enabled = !fx->IsEnabled();
            {
                daisy::ScopedIrqBlocker block;
                router_->lanes[lane].SetEffectEnabled(slot, enabled);
            }
            Reply("OK enabled = %s\n", enabled ? "true" : "false");
            return;
        }

        if (strcmp(t[3], "param") != 0 || n < 5) {
            Reply("ERR usage: toggle <lane> <slot> enabled|param [name]\n");
            return;
        }
        EffectParamInfo info;
        if (!BinaryParamInfo(fx, t[4], info)) {
            Reply("ERR parameter is not binary: %s\n", t[4]);
            return;
        }

        const float current = fx->GetParam(t[4]);
        const float value = current > (info.min + info.max) * 0.5f ? info.min : info.max;
        {
            daisy::ScopedIrqBlocker block;
            fx->SetParam(t[4], value);
        }
        ReplyFloat("OK %s = ", t[4], value, 4, "\n");
    }

    // ─── params <lane> <slot> ────────────────────────────────────────────────
    void CmdParams(char** t, int n) {
        if (n < 3) { Reply("ERR usage: params <lane> <slot>\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane) || !ValidSlot(lane, slot)) return;

        Effect* fx = router_->lanes[lane].slots[slot];
        Reply("PARAMS [%s] %s\n", fx->GetName(), fx->GetParamList());
    }

    // ─── telemetry <lane> <slot> ────────────────────────────────────────────
    void CmdTelemetry(char** t, int n) {
        if (n < 3) { Reply("ERR usage: telemetry <lane> <slot>\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane) || !ValidSlot(lane, slot)) return;

        EffectTelemetry telemetry;
        bool available = false;
        {
            daisy::ScopedIrqBlocker block;
            available = router_->lanes[lane].slots[slot]->GetTelemetry(telemetry);
        }
        if (!available) { Reply("ERR telemetry unavailable\n"); return; }

        int pos = 0;
        Append(json_buf_, JSON_BUF_LEN, pos,
               "{\"lane\":%d,\"slot\":%d,\"valid\":%s,\"note\":%d,\"frequency\":",
               lane, slot, telemetry.valid ? "true" : "false", telemetry.note);
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, telemetry.frequency_hz, 3);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"cents\":");
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, telemetry.cents, 2);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"confidence\":");
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, telemetry.confidence, 3);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"input_rms\":");
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, telemetry.input_rms, 6);
        Append(json_buf_, JSON_BUF_LEN, pos, "}\n");
        SendBuffer(json_buf_, pos);
    }

    // ─── bypass <lane> <slot> <0|1> ─────────────────────────────────────────
    void CmdBypass(char** t, int n) {
        if (n < 4) { Reply("ERR usage: bypass <lane> <slot> <0|1>\n"); return; }
        int lane = atoi(t[1]);
        int slot = atoi(t[2]);
        if (!ValidLane(lane) || !ValidSlot(lane, slot)) return;

        bool enabled = (atoi(t[3]) != 0);
        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].SetEffectEnabled(slot, enabled);
        }
        Reply("OK bypass lane %d slot %d = %s\n", lane, slot, enabled ? "on" : "off");
    }

    // ─── states <hex-mask> ──────────────────────────────────────────────────
    void CmdStates(char** t, int n) {
        if (n < 2 || strlen(t[1]) < 3 || strlen(t[1]) > 10
            || t[1][0] != '0' || (t[1][1] != 'x' && t[1][1] != 'X')) {
            Reply("ERR usage: states 0x<up-to-8-hex-digits>\n");
            return;
        }
        char* end = nullptr;
        const unsigned long parsed = strtoul(t[1], &end, 0);
        if (end == t[1] || *end != '\0') {
            Reply("ERR invalid effect state mask\n");
            return;
        }
        {
            daisy::ScopedIrqBlocker block;
            router_->ApplyEffectEnabledMask(static_cast<uint32_t>(parsed));
        }
        Reply("OK effect states applied\n");
    }

    // ─── clear <lane> ────────────────────────────────────────────────────────
    void CmdClear(char** t, int n) {
        if (n < 2) { Reply("ERR usage: clear <lane>\n"); return; }
        int lane = atoi(t[1]);
        if (!ValidLane(lane)) return;

        Effect* removed[Router::MAX_SLOTS] = {};
        int removed_count = 0;
        {
            daisy::ScopedIrqBlocker block;
            removed_count = router_->lanes[lane].count;
            for (int i = 0; i < removed_count; i++) {
                removed[i] = router_->lanes[lane].slots[i];
            }
            router_->lanes[lane].Clear();
            router_->RefreshConnectionAddresses();
        }
        for (int i = 0; i < removed_count; i++) delete removed[i];
        Reply("OK cleared lane %d\n", lane);
    }

    // ─── route <lane> <input> <output> ───────────────────────────────────────
    void CmdRoute(char** t, int n) {
        if (n < 4) { Reply("ERR usage: route <lane> <input> <output>\n"); return; }
        int lane = atoi(t[1]);
        if (!ValidLane(lane)) return;

        InputSource input;
        OutputDest output;
        if (!ParseInput(t[2], input)) {
            Reply("ERR invalid input source: %s\n", t[2]);
            return;
        }
        if (!Router::InputFeedsEarlierLane(lane, input)) {
            Reply("ERR lane inputs must come from an earlier lane\n");
            return;
        }
        if (!ParseOutput(t[3], output)) {
            Reply("ERR invalid output destination: %s\n", t[3]);
            return;
        }

        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].input = input;
            router_->lanes[lane].output = output;
        }
        Reply("OK route lane %d: %s -> %s\n", lane, t[2], t[3]);
    }

    // ─── split <even-lane> <slot> / unsplit <even-lane> ─────────────────────
    void CmdSplit(char** t, int n) {
        if (n < 3) { Reply("ERR usage: split <lane> <slot>\n"); return; }
        const int lane = atoi(t[1]);
        if (!ValidLane(lane)) return;
        if ((lane % 2) != 0 || lane + 1 >= Router::MAX_LANES) {
            Reply("ERR split must start on lane 0 or lane 2\n");
            return;
        }
        const int slot = atoi(t[2]);
        if (slot < 0 || slot > router_->lanes[lane].count) {
            Reply("ERR split slot must be between 0 and %d\n", router_->lanes[lane].count);
            return;
        }
        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].split_slot = slot;
        }
        Reply("OK split lanes %d/%d after slot %d\n", lane, lane + 1, slot);
    }

    void CmdUnsplit(char** t, int n) {
        if (n < 2) { Reply("ERR usage: unsplit <lane>\n"); return; }
        const int lane = atoi(t[1]);
        if (!ValidLane(lane)) return;
        if ((lane % 2) != 0 || lane + 1 >= Router::MAX_LANES) {
            Reply("ERR split must start on lane 0 or lane 2\n");
            return;
        }
        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].split_slot = -1;
        }
        Reply("OK unsplit lanes %d/%d\n", lane, lane + 1);
    }

    // ─── connect <source_lane> <source_slot> <target_lane> <target_slot> ────
    void CmdConnect(char** t, int n) {
        if (n < 5) { Reply("ERR usage: connect <source_lane> <source_slot> <target_lane> <target_slot>\n"); return; }
        const int source_lane = atoi(t[1]);
        const int source_slot = atoi(t[2]);
        const int target_lane = atoi(t[3]);
        const int target_slot = atoi(t[4]);
        if (!ValidLane(source_lane) || !ValidLane(target_lane)) return;
        if (!ValidSlot(source_lane, source_slot) || !ValidSlot(target_lane, target_slot)) return;
        bool connected = false;
        {
            daisy::ScopedIrqBlocker block;
            connected = router_->ConnectEffects(source_lane, source_slot, target_lane, target_slot);
        }
        if (!connected) { Reply("ERR connections must flow from an earlier effect to a later effect\n"); return; }
        Reply("OK connected %d:%d -> %d:%d\n", source_lane, source_slot, target_lane, target_slot);
    }

    // ─── disconnect <target_lane> <target_slot> ─────────────────────────────
    void CmdDisconnect(char** t, int n) {
        if (n < 3) { Reply("ERR usage: disconnect <target_lane> <target_slot>\n"); return; }
        const int lane = atoi(t[1]);
        const int slot = atoi(t[2]);
        if (!ValidLane(lane)) return;
        if (!ValidSlot(lane, slot)) return;
        {
            daisy::ScopedIrqBlocker block;
            if (!router_->DisconnectEffect(lane, slot)) return;
        }
        Reply("OK disconnected input %d:%d\n", lane, slot);
    }

    // ─── level <lane> <value> ────────────────────────────────────────────────
    void CmdLevel(char** t, int n) {
        if (n < 3) { Reply("ERR usage: level <lane> <value>\n"); return; }
        int lane = atoi(t[1]);
        if (!ValidLane(lane)) return;

        const float level = static_cast<float>(atof(t[2]));
        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].level = level;
        }
        ReplyLevel(lane, level);
    }

    // ─── input_level <lane> <value> ─────────────────────────────────────────
    void CmdInputLevel(char** t, int n) {
        if (n < 3) { Reply("ERR usage: input_level <lane> <value>\n"); return; }
        const int lane = atoi(t[1]);
        if (!ValidLane(lane)) return;

        float level = static_cast<float>(atof(t[2]));
        if (!std::isfinite(level)) { Reply("ERR input level must be finite\n"); return; }
        if (level < 0.0f) level = 0.0f;
        if (level > 2.0f) level = 2.0f;
        {
            daisy::ScopedIrqBlocker block;
            router_->lanes[lane].input_level = level;
        }
        ReplyInputLevel(lane, level);
    }

    // ─── status [lane <lane>|slot <lane> <slot>] ─────────────────────────────
    void CmdStatus(char** t, int n) {
        if (n == 1) {
            Reply("{\"lane_count\":%d,\"max_slots\":%d}\n", Router::MAX_LANES, Router::MAX_SLOTS);
            return;
        }
        if (strcmp(t[1], "lane") == 0) {
            if (n < 3) { Reply("ERR usage: status lane <lane>\n"); return; }
            CmdLaneStatus(atoi(t[2]));
            return;
        }
        if (strcmp(t[1], "slot") == 0) {
            if (n < 4) { Reply("ERR usage: status slot <lane> <slot>\n"); return; }
            CmdSlotStatus(atoi(t[2]), atoi(t[3]));
            return;
        }
        Reply("ERR usage: status [lane <lane>|slot <lane> <slot>]\n");
    }

    void CmdLaneStatus(int lane_index) {
        if (!ValidLane(lane_index)) return;
        int pos = 0;
        auto& lane = router_->lanes[lane_index];
        Append(json_buf_, JSON_BUF_LEN, pos,
               "{\"lane\":%d,\"active\":%s,\"input\":\"%s\",\"output\":\"%s\",\"split_slot\":%d,\"input_level\":",
               lane_index,
               lane.active ? "true" : "false",
               InputName(lane.input),
               OutputName(lane.output),
               lane.split_slot);
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, lane.input_level, 4);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"level\":");
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, lane.level, 4);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"effects\":[");
        for (int slot = 0; slot < lane.count; slot++) {
            Effect* fx = lane.slots[slot];
            if (slot > 0) Append(json_buf_, JSON_BUF_LEN, pos, ",");
            Append(json_buf_, JSON_BUF_LEN, pos,
                   "{\"slot\":%d,\"name\":\"%s\",\"enabled\":%s,\"input_from_lane\":%d,\"input_from_slot\":%d}",
                   slot, fx->GetName(), fx->IsEnabled() ? "true" : "false",
                   lane.input_source_lanes[slot], lane.input_source_slots[slot]);
        }
        Append(json_buf_, JSON_BUF_LEN, pos, "]}\n");
        SendBuffer(json_buf_, pos);
    }

    void CmdSlotStatus(int lane_index, int slot_index) {
        if (!ValidLane(lane_index) || !ValidSlot(lane_index, slot_index)) return;
        Effect* fx = router_->lanes[lane_index].slots[slot_index];
        int pos = 0;
        Append(json_buf_, JSON_BUF_LEN, pos,
               "{\"lane\":%d,\"slot\":%d,\"name\":\"%s\",\"enabled\":%s,\"input_from_lane\":%d,\"input_from_slot\":%d,\"params\":{",
               lane_index, slot_index, fx->GetName(), fx->IsEnabled() ? "true" : "false",
               router_->lanes[lane_index].input_source_lanes[slot_index],
               router_->lanes[lane_index].input_source_slots[slot_index]);
        EmitParams(json_buf_, JSON_BUF_LEN, pos, fx);
         Append(json_buf_, JSON_BUF_LEN, pos, "},\"param_info\":{");
         EmitParamInfo(json_buf_, JSON_BUF_LEN, pos, fx);
         Append(json_buf_, JSON_BUF_LEN, pos, "}}\n");
        SendBuffer(json_buf_, pos);
    }

    void CmdLooper(char** t, int n) {
        if (!looper_) {
            Reply("ERR looper unavailable\n");
            return;
        }
        if (n == 1 || strcmp(t[1], "status") == 0) {
            ThreeTrackLooper::TrackStatus status[ThreeTrackLooper::TrackCount];
            uint32_t master_length = 0;
            uint32_t transport_position = 0;
            {
                daisy::ScopedIrqBlocker block;
                for (uint8_t track = 0; track < ThreeTrackLooper::TrackCount; ++track) {
                    status[track] = looper_->GetStatus(track);
                }
                master_length = looper_->GetMasterLength();
                transport_position = looper_->GetTransportPosition();
            }
            int pos = 0;
            Append(json_buf_, JSON_BUF_LEN, pos,
                   "{\"max_seconds\":60,\"master_length_frames\":%lu,\"transport_position_frames\":%lu,\"tracks\":[",
                   static_cast<unsigned long>(master_length),
                   static_cast<unsigned long>(transport_position));
            for (uint8_t track = 0; track < ThreeTrackLooper::TrackCount; ++track) {
                if (track > 0) Append(json_buf_, JSON_BUF_LEN, pos, ",");
                Append(json_buf_, JSON_BUF_LEN, pos,
                       "{\"track\":%u,\"state\":\"%s\",\"length_frames\":%lu,\"position_frames\":%lu,\"length_seconds\":",
                       track,
                       ThreeTrackLooper::StateName(status[track].state),
                       static_cast<unsigned long>(status[track].length_frames),
                       static_cast<unsigned long>(status[track].position_frames));
                AppendFloat(json_buf_, JSON_BUF_LEN, pos, status[track].length_seconds, 3);
                Append(json_buf_, JSON_BUF_LEN, pos, "}");
            }
            Append(json_buf_, JSON_BUF_LEN, pos, "]}\n");
            SendBuffer(json_buf_, pos);
            return;
        }
        if (n < 3 || (strcmp(t[1], "trigger") != 0 && strcmp(t[1], "clear") != 0)) {
            Reply("ERR usage: looper [status|trigger <track>|clear <track>]\n");
            return;
        }
        const int track = atoi(t[2]);
        if (track < 0 || track >= ThreeTrackLooper::TrackCount) {
            Reply("ERR invalid looper track %d\n", track);
            return;
        }
        {
            daisy::ScopedIrqBlocker block;
            if (strcmp(t[1], "trigger") == 0) looper_->Trigger(static_cast<uint8_t>(track));
            else looper_->Clear(static_cast<uint8_t>(track));
        }
        const ThreeTrackLooper::TrackStatus status = looper_->GetStatus(static_cast<uint8_t>(track));
        Reply("OK looper track %d %s\n", track, ThreeTrackLooper::StateName(status.state));
    }

    void EmitParams(char* out, int max, int& pos, Effect* effect) {
        SerialResponseBuilder::EmitParams(out, max, pos, effect);
    }

    void EmitParamInfo(char* out, int max, int& pos, Effect* effect) {
        SerialResponseBuilder::EmitParamInfo(out, max, pos, effect);
    }

    // ─── info ────────────────────────────────────────────────────────────────
    // Returns static system capabilities as JSON (call once at connection).
    void CmdInfo() {
         int pos = 0;
         Append(json_buf_, JSON_BUF_LEN, pos,
             "{\"sample_rate\":");
         AppendFloat(json_buf_, JSON_BUF_LEN, pos, sample_rate_, 0);
         Append(json_buf_, JSON_BUF_LEN, pos,
             ",\"max_lanes\":%d,\"max_slots\":%d,",
             Router::MAX_LANES, Router::MAX_SLOTS);
         Append(json_buf_, JSON_BUF_LEN, pos, "\"effects\":[");
         for (int index = 0; index < EffectRegistry::Count(); index++) {
             if (index > 0) Append(json_buf_, JSON_BUF_LEN, pos, ",");
             Append(json_buf_, JSON_BUF_LEN, pos,
                 "{\"name\":\"%s\",\"category\":\"%s\"}",
                 EffectRegistry::NameAt(index),
                 EffectRegistry::CategoryName(EffectRegistry::CategoryAt(index)));
         }
         Append(json_buf_, JSON_BUF_LEN, pos, "],");
         Append(json_buf_, JSON_BUF_LEN, pos,
             "\"inputs\":[\"none\",\"in1\",\"in2\",\"mix\",\"lane0\",\"lane1\",\"lane2\",\"lane3\"],");
         Append(json_buf_, JSON_BUF_LEN, pos,
             "\"outputs\":[\"out1\",\"out2\",\"both\",\"none\"],");
         Append(json_buf_, JSON_BUF_LEN, pos,
             "\"commands\":[\"add\",\"insert\",\"remove\",\"swap\",\"move\",\"set\",\"get\",\"toggle\",\"bypass\",\"states\",\"clear\",\"route\",\"split\",\"unsplit\",\"connect\",\"disconnect\",\"level\",\"input_level\",\"params\",");
         Append(json_buf_, JSON_BUF_LEN, pos,
             "\"telemetry\",\"status\",\"status lane\",\"status slot\",\"info\",\"effect\",\"tempo\",\"tempo tap\",\"tempo set\",\"looper\",\"looper status\",\"looper trigger\",\"looper clear\",\"ping\",\"loopback\",\"cpu_usage\",\"expression\",\"storage\",\"dfu\"]}\n");
         SendBuffer(json_buf_, pos);
    }

    void CmdEffectInfo(char** t, int n) {
        if (n < 2) { Reply("ERR usage: effect <effect>\n"); return; }

        int pos = 0;
        Append(json_buf_, JSON_BUF_LEN, pos, "{");
        EmitRegisteredEffectInfo(json_buf_, JSON_BUF_LEN, pos, t[1]);
        Append(json_buf_, JSON_BUF_LEN, pos, "}\n");
        SendBuffer(json_buf_, pos);
    }

    void CmdPing() {
        Reply("PONG ChimeraMultiFX\n");
    }

    void CmdUartDiag() {
        if (!uart_) {
            Reply("UART unavailable\n");
            return;
        }
        Reply("UART listening=%d error=%d rx_bytes=%lu rx_restarts=%lu rx_restart_failures=%lu tx_failures=%lu framing_errors=%lu\n",
              uart_->IsListening() ? 1 : 0,
              uart_->CheckError(),
              static_cast<unsigned long>(transport_.RxByteCount()),
              static_cast<unsigned long>(transport_.RxRestartCount()),
              static_cast<unsigned long>(transport_.RxRestartFailureCount()),
              static_cast<unsigned long>(transport_.TxFailureCount()),
              static_cast<unsigned long>(framing_error_count_));
    }

    void CmdUartRestart() {
        Reply(transport_.RestartUartReceive()
            ? "OK UART receive restarted\n"
            : "ERR UART receive restart failed\n");
    }

    void CmdCpuUsage() {
        const uint32_t usage = audio_cpu_usage_hundredths_;
        Reply("CPU Usage: %u.%02u%%\n", usage / 100, usage % 100);
    }

    void CmdExpression(char** t, int n) {
        if (n == 2 && strcmp(t[1], "values") == 0) {
            int pos = 0;
            int emitted = 0;
            Append(json_buf_, JSON_BUF_LEN, pos, "{\"values\":[");
            for (int index = 0; index < router_->ExpressionAssignmentCount(); ++index) {
                Router::ExpressionAssignment assignment;
                if (!router_->ExpressionAssignmentAt(index, assignment)
                    || assignment.lane >= Router::MAX_LANES
                    || assignment.slot >= router_->lanes[assignment.lane].count) continue;
                Effect* effect = router_->lanes[assignment.lane].slots[assignment.slot];
                if (emitted++ > 0) Append(json_buf_, JSON_BUF_LEN, pos, ",");
                Append(json_buf_, JSON_BUF_LEN, pos,
                       "{\"pedal\":%u,\"lane\":%u,\"slot\":%u,\"parameter\":\"%s\",\"value\":",
                       assignment.pedal, assignment.lane, assignment.slot, assignment.parameter);
                AppendFloat(json_buf_, JSON_BUF_LEN, pos, effect->GetParam(assignment.parameter), 4);
                Append(json_buf_, JSON_BUF_LEN, pos, "}");
            }
            Append(json_buf_, JSON_BUF_LEN, pos, "]}\n");
            SendBuffer(json_buf_, pos);
            return;
        }
        if (n > 1) {
            if (strcmp(t[1], "reset") == 0 && n == 2) {
                {
                    daisy::ScopedIrqBlocker block;
                    router_->ClearExpressionAssignments();
                    for (int pedal = 0; pedal < Router::EXPRESSION_PEDALS; ++pedal) {
                        router_->ClearExpressionCalibration(pedal);
                    }
                }
                Reply("OK expression configuration reset\n");
                return;
            }
            if (strcmp(t[1], "calibrate") == 0 && n == 5) {
                const int pedal = ParseInteger(t[2]);
                const float heel = ParseFloat(t[3]);
                const float toe = ParseFloat(t[4]);
                if (pedal < 0 || pedal >= Router::EXPRESSION_PEDALS
                    || !std::isfinite(heel) || !std::isfinite(toe)) {
                    Reply("ERR invalid expression calibration\n");
                    return;
                }
                bool calibrated;
                {
                    daisy::ScopedIrqBlocker block;
                    calibrated = router_->SetExpressionCalibration(pedal, heel, toe);
                }
                if (!calibrated) {
                    Reply("ERR expression heel and toe must be in range and distinct\n");
                    return;
                }
                Reply("OK expression %d calibrated\n", pedal + 1);
                return;
            }
            if (strcmp(t[1], "clearcal") == 0 && n == 3) {
                const int pedal = ParseInteger(t[2]);
                if (pedal < 0 || pedal >= Router::EXPRESSION_PEDALS) {
                    Reply("ERR invalid expression pedal\n");
                    return;
                }
                {
                    daisy::ScopedIrqBlocker block;
                    router_->ClearExpressionCalibration(pedal);
                }
                Reply("OK expression %d calibration cleared\n", pedal + 1);
                return;
            }
            if (strcmp(t[1], "clear") == 0 && n == 2) {
                {
                    daisy::ScopedIrqBlocker block;
                    router_->ClearExpressionAssignments();
                }
                Reply("OK expression assignments cleared\n");
                return;
            }
            const bool assigning = strcmp(t[1], "assign") == 0;
            const bool unassigning = strcmp(t[1], "unassign") == 0;
            if ((assigning || unassigning) && n == 6) {
                const int pedal = ParseInteger(t[2]);
                const int lane = ParseInteger(t[3]);
                const int slot = ParseInteger(t[4]);
                if (pedal < 0 || pedal >= Router::EXPRESSION_PEDALS
                    || lane < 0 || lane >= Router::MAX_LANES
                    || slot < 0 || slot >= Router::MAX_SLOTS) {
                    Reply("ERR invalid expression assignment target\n");
                    return;
                }
                bool changed;
                {
                    daisy::ScopedIrqBlocker block;
                    changed = assigning
                        ? router_->AssignExpression(pedal, lane, slot, t[5])
                        : router_->UnassignExpression(pedal, lane, slot, t[5]);
                }
                if (!changed) {
                    Reply("ERR invalid expression assignment\n");
                    return;
                }
                Reply("OK expression %s pedal %d target %d:%d %s\n",
                      assigning ? "assigned" : "unassigned", pedal + 1, lane, slot, t[5]);
                return;
            }
            Reply("ERR usage: expression [assign|unassign <pedal> <lane> <slot> <param>|calibrate <pedal> <heel> <toe>|clearcal <pedal>|clear|reset]\n");
            return;
        }

        if (expression_read_callback_ == nullptr) {
            Reply("ERR expression ADC unavailable\n");
            return;
        }
        int pos = 0;
        Append(json_buf_, JSON_BUF_LEN, pos, "{\"pedals\":[");
        for (int pedal = 0; pedal < Router::EXPRESSION_PEDALS; ++pedal) {
            float raw = expression_read_callback_(static_cast<uint8_t>(pedal));
            if (!std::isfinite(raw)) raw = 0.0f;
            if (raw < 0.0f) raw = 0.0f;
            if (raw > 1.0f) raw = 1.0f;
            uint32_t counts = static_cast<uint32_t>(raw * 65536.0f);
            if (counts > 65535u) counts = 65535u;
            if (pedal > 0) Append(json_buf_, JSON_BUF_LEN, pos, ",");
            Append(json_buf_, JSON_BUF_LEN, pos, "{\"pedal\":%d,\"raw\":", pedal);
            AppendFloat(json_buf_, JSON_BUF_LEN, pos, raw, 6);
            Append(json_buf_, JSON_BUF_LEN, pos, ",\"adc\":%lu}", static_cast<unsigned long>(counts));
        }
        Append(json_buf_, JSON_BUF_LEN, pos, "],\"raw\":");
        float first_raw = expression_read_callback_(0);
        if (!std::isfinite(first_raw)) first_raw = 0.0f;
        if (first_raw < 0.0f) first_raw = 0.0f;
        if (first_raw > 1.0f) first_raw = 1.0f;
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, first_raw, 6);
        const uint32_t first_counts = first_raw >= 1.0f ? 65535u : static_cast<uint32_t>(first_raw * 65536.0f);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"adc\":%lu", static_cast<unsigned long>(first_counts));
        Append(json_buf_, JSON_BUF_LEN, pos, "}\n");
        SendBuffer(json_buf_, pos);
    }

    void CmdAudioRate() {
        const uint32_t rate = audio_rate_hz_hundredths_;
        Reply("Audio Rate: %u.%02u Hz (configured %.0f Hz)\n",
              rate / 100, rate % 100, sample_rate_);
    }

    void CmdTempo(char** t, int n) {
        if (!tempo_) { Reply("ERR tempo unavailable\n"); return; }

        if (n == 2 && strcmp(t[1], "tap") == 0) {
            const uint32_t now = daisy::System::GetNow();
            daisy::ScopedIrqBlocker block;
            tempo_->Tap(now);
            router_->SetTempo(tempo_->Bpm(), true);
        } else if (n == 3 && strcmp(t[1], "set") == 0) {
            char* end = nullptr;
            const float bpm = strtof(t[2], &end);
            if (!end || *end != '\0' || !std::isfinite(bpm)
                || bpm < TempoClock::kMinBpm || bpm > TempoClock::kMaxBpm) {
                Reply("ERR tempo must be 30-300 BPM\n");
                return;
            }
            tempo_->SetBpm(bpm);
            router_->SetTempo(tempo_->Bpm(), false);
        } else if (n != 1) {
            Reply("ERR usage: tempo [tap|set <bpm>]\n");
            return;
        }

        int pos = 0;
        Append(json_buf_, JSON_BUF_LEN, pos, "{\"bpm\":");
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, tempo_->Bpm(), 2);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"ms_per_beat\":");
        AppendFloat(json_buf_, JSON_BUF_LEN, pos, tempo_->BeatDurationSeconds() * 1000.0f, 2);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"tap_count\":%u}\n",
               static_cast<unsigned>(tempo_->TapCount()));
        SendBuffer(json_buf_, pos);
    }

    void CmdStorage(char** t, int n) {
        if (n > 1) {
            if (n != 3 || strcmp(t[1], "format") != 0
                || strcmp(t[2], "CONFIRM") != 0) {
                Reply("ERR usage: storage [format CONFIRM]\n");
                return;
            }
            if (storage_format_callback_ == nullptr) {
                Reply("ERR storage format unavailable\n");
                return;
            }
            storage_format_callback_();
        } else if ((!storage_mounted_ || !storage_readable_ || !storage_writable_)
                   && storage_refresh_callback_ != nullptr) {
            storage_refresh_callback_();
        }

        int pos = 0;
        Append(json_buf_, JSON_BUF_LEN, pos,
               "{\"mounted\":%s,\"readable\":%s,\"writable\":%s,"
               "\"filesystem\":\"%s\",\"total_bytes\":",
               storage_mounted_ ? "true" : "false",
               storage_readable_ ? "true" : "false",
               storage_writable_ ? "true" : "false",
               storage_filesystem_);
        AppendUint64(json_buf_, JSON_BUF_LEN, pos, storage_total_bytes_);
        Append(json_buf_, JSON_BUF_LEN, pos, ",\"used_bytes\":");
        AppendUint64(json_buf_, JSON_BUF_LEN, pos, storage_used_bytes_);
        Append(json_buf_, JSON_BUF_LEN, pos,
               ",\"roles\":[\"samples\",\"loops\",\"impulse_responses\"],"
               "\"last_error\":\"%s\"}\n",
               storage_last_error_);
        SendBuffer(json_buf_, pos);
    }

    void CmdSetPin(char** t, int n) {
        if (n < 3) { Reply("ERR usage: setpin <pin> <0|1>\n"); return; }
        int pin = atoi(t[1]);
        if (pin < 0 || pin > 31) { Reply("ERR invalid pin %d\n", pin); return; }
        bool val = (atoi(t[2]) != 0);
        dsy_gpio gpio;
        gpio.pin = daisy::DaisySeed::GetPin(static_cast<uint8_t>(pin));
        gpio.mode = DSY_GPIO_MODE_OUTPUT_PP;
        gpio.pull = DSY_GPIO_NOPULL;
        dsy_gpio_init(&gpio);
        dsy_gpio_write(&gpio, val ? 1 : 0);
        Reply("OK set pin %d = %s\n", pin, val ? "high" : "low");
    }

    void CmdGetPin(char** t, int n) {
        if (n < 2) { Reply("ERR usage: getpin <pin>\n"); return; }
        int pin = atoi(t[1]);
        if (pin < 0 || pin > 31) { Reply("ERR invalid pin %d\n", pin); return; }
        dsy_gpio gpio;
        gpio.pin = daisy::DaisySeed::GetPin(static_cast<uint8_t>(pin));
        gpio.mode = DSY_GPIO_MODE_INPUT;
        gpio.pull = DSY_GPIO_PULLDOWN;
        dsy_gpio_init(&gpio);
        Reply("PIN %d = %d\n", pin, dsy_gpio_read(&gpio) ? 1 : 0);
    }

    void CmdDfu() {
        Reply("OK rebooting to Daisy bootloader DFU\n");
        dfu_requested_ = true;
    }

    void EmitRegisteredEffectInfo(char* out, int max, int& pos, const char* name) {
        Effect* fx = CreateFromName(name);
        if (!fx) {
            Append(out, max, pos, "\"%s\":{\"category\":\"unknown\",\"params\":{}}", name);
            return;
        }

        Append(out, max, pos, "\"%s\":{\"category\":\"%s\",\"params\":{", name, CategoryName(fx->GetCategory()));
        EmitParamInfo(out, max, pos, fx);
        Append(out, max, pos, "}}");
        delete fx;
    }

    // ─── Effect Factory ──────────────────────────────────────────────────────
    // This is the single place that maps a name string to a concrete type.
    Effect* CreateFromName(const char* name) {
        Effect* effect = EffectRegistry::Create(name, sample_rate_);
        if (effect && tempo_) effect->SetTempo(tempo_->Bpm(), false);
        return effect;
    }

    // ─── Parsers ─────────────────────────────────────────────────────────────
    bool ParseInput(const char* s, InputSource& source) {
        if (strcmp(s, "none") == 0)  source = InputSource::In_None;
        else if (strcmp(s, "in1") == 0) source = InputSource::In_1;
        else if (strcmp(s, "in2") == 0) source = InputSource::In_2;
        else if (strcmp(s, "mix") == 0) source = InputSource::In_Mix;
        else if (strcmp(s, "lane0") == 0) source = InputSource::Lane_0;
        else if (strcmp(s, "lane1") == 0) source = InputSource::Lane_1;
        else if (strcmp(s, "lane2") == 0) source = InputSource::Lane_2;
        else if (strcmp(s, "lane3") == 0) source = InputSource::Lane_3;
        else return false;
        return true;
    }

    bool ParseOutput(const char* s, OutputDest& destination) {
        if (strcmp(s, "out1") == 0) destination = OutputDest::Out_1;
        else if (strcmp(s, "out2") == 0) destination = OutputDest::Out_2;
        else if (strcmp(s, "both") == 0) destination = OutputDest::Out_Both;
        else if (strcmp(s, "none") == 0) destination = OutputDest::Out_None;
        else return false;
        return true;
    }

    const char* InputName(InputSource s) {
        switch (s) {
            case InputSource::In_None: return "none";
            case InputSource::In_1:   return "in1";
            case InputSource::In_2:   return "in2";
            case InputSource::In_Mix: return "mix";
            case InputSource::Lane_0: return "lane0";
            case InputSource::Lane_1: return "lane1";
            case InputSource::Lane_2: return "lane2";
            case InputSource::Lane_3: return "lane3";
            default: return "?";
        }
    }

    const char* OutputName(OutputDest d) {
        switch (d) {
            case OutputDest::Out_1:    return "out1";
            case OutputDest::Out_2:    return "out2";
            case OutputDest::Out_Both: return "both";
            case OutputDest::Out_None: return "none";
            default: return "?";
        }
    }

    const char* CategoryName(EffectCategory category) {
        return EffectRegistry::CategoryName(category);
    }

    // ─── Validation ──────────────────────────────────────────────────────────
    bool ValidLane(int lane) {
        if (lane < 0 || lane >= Router::MAX_LANES) {
            Reply("ERR invalid lane %d\n", lane);
            return false;
        }
        return true;
    }

    bool ValidSlot(int lane, int slot) {
        if (slot < 0 || slot >= router_->lanes[lane].count) {
            Reply("ERR invalid slot %d (lane %d has %d)\n", slot, lane, router_->lanes[lane].count);
            return false;
        }
        return true;
    }

    // ─── Utilities ───────────────────────────────────────────────────────────
    bool IsBoolStr(const char* s) {
        return strcmp(s, "true") == 0 || strcmp(s, "false") == 0
            || strcmp(s, "on") == 0   || strcmp(s, "off") == 0;
    }

    bool ParseBool(const char* s) {
        return strcmp(s, "true") == 0 || strcmp(s, "on") == 0;
    }

    int ParseInteger(const char* value) {
        if (!value || *value == '\0') return -1;
        char* end = nullptr;
        const long parsed = strtol(value, &end, 10);
        if (!end || *end != '\0' || parsed < 0 || parsed > 2147483647L) return -1;
        return static_cast<int>(parsed);
    }

    float ParseFloat(const char* value) {
        if (!value || *value == '\0') return NAN;
        char* end = nullptr;
        const float parsed = strtof(value, &end);
        return end && *end == '\0' ? parsed : NAN;
    }

    int Tokenize(char* str, char** tokens, int max) {
        int count = 0;
        char* tok = strtok(str, " \t");
        while (tok && count < max) {
            tokens[count++] = tok;
            tok = strtok(nullptr, " \t");
        }
        return count;
    }

    void Reply(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        int len = vsnprintf(tx_buf_, sizeof(tx_buf_), fmt, args);
        va_end(args);
        if (len < 0) return;
        if (len >= static_cast<int>(sizeof(tx_buf_))) {
            len = static_cast<int>(sizeof(tx_buf_)) - 1;
        }
        SendBuffer(tx_buf_, len);
    }

    void ReplyUsbOnly(const char* message) {
        int len = static_cast<int>(strlen(message));
        if (usb_ && len > 0) {
            usb_->TransmitInternal(reinterpret_cast<uint8_t*>(const_cast<char*>(message)), static_cast<size_t>(len));
        }
    }

    void ReplyFloat(const char* prefix_fmt, const char* name, float value, int decimals, const char* suffix) {
        int pos = 0;
        Append(tx_buf_, TX_BUF_LEN, pos, prefix_fmt, name);
        AppendFloat(tx_buf_, TX_BUF_LEN, pos, value, decimals);
        Append(tx_buf_, TX_BUF_LEN, pos, "%s", suffix);
        SendBuffer(tx_buf_, pos);
    }

    void ReplyLevel(int lane, float value) {
        int pos = 0;
        Append(tx_buf_, TX_BUF_LEN, pos, "OK level lane %d = ", lane);
        AppendFloat(tx_buf_, TX_BUF_LEN, pos, value, 2);
        Append(tx_buf_, TX_BUF_LEN, pos, "\n");
        SendBuffer(tx_buf_, pos);
    }

    void ReplyInputLevel(int lane, float value) {
        int pos = 0;
        Append(tx_buf_, TX_BUF_LEN, pos, "OK input level lane %d = ", lane);
        AppendFloat(tx_buf_, TX_BUF_LEN, pos, value, 2);
        Append(tx_buf_, TX_BUF_LEN, pos, "\n");
        SendBuffer(tx_buf_, pos);
    }

    void Append(char* out, int max, int& pos, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        char formatted[256];
        vsnprintf(formatted, sizeof(formatted), fmt, args);
        va_end(args);
        SerialResponseBuilder::Append(out, max, pos, "%s", formatted);
    }

    void AppendFloat(char* out, int max, int& pos, float value, int decimals) {
        SerialResponseBuilder::AppendFloat(out, max, pos, value, decimals);
    }

    void AppendUint64(char* out, int max, int& pos, uint64_t value) {
        char digits[21];
        int index = static_cast<int>(sizeof(digits)) - 1;
        digits[index] = '\0';
        do {
            digits[--index] = static_cast<char>('0' + (value % 10));
            value /= 10;
        } while (value > 0 && index > 0);
        SerialResponseBuilder::Append(out, max, pos, "%s", digits + index);
    }

    void SendBuffer(char* out, int len) {
        if (response_prefix_[0] != '\0') {
            memmove(out + RESPONSE_PREFIX_LEN, out, static_cast<size_t>(len));
            memcpy(out, response_prefix_, REQUEST_ID_LEN);
            out[REQUEST_ID_LEN] = ' ';
            len += RESPONSE_PREFIX_LEN;
        }
        transport_.Send(out, static_cast<size_t>(len), reply_target_);
    }

    void DrainUart() {
        if (!uart_) return;

        uint8_t ignored = 0;
        while (uart_->BlockingReceive(&ignored, 1, 1) == daisy::UartHandler::Result::OK) {}
    }
};
