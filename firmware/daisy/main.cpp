// =============================================================================
// ChimeraMultiFX — Main Entry Point
// =============================================================================
// Effects are created dynamically via UART serial commands.
// No effects are pre-instantiated — the SerialController handles everything.
// =============================================================================
#include "daisy_seed.h"
#include "Router.h"
#include "SerialController.h"
#include "include/core/DaisyStorage.h"
#include "include/core/TempoClock.h"
#include "include/core/ThreeTrackLooper.h"

using namespace daisy;

// ==========================================
// Hardware & Global State
// ==========================================
static DaisySeed hw;
static Router router; // Audio routing engine that manages lanes and effects
static TempoClock tempo;
static ThreeTrackLooper looper;
static SerialController serial; // UART command interface that allows dynamic control of the router and effects
static UartHandler esp_uart;
static uint8_t esp_uart_rx_dma_buffer[SerialController::UART_RX_DMA_BUFFER_LEN];

float ReadExpressionInput(uint8_t pedal) {
    return pedal < Router::EXPRESSION_PEDALS ? hw.adc.GetFloat(pedal) : 0.0f;
}

void ApplyStorageStatus() {
    const DaisyStorage::Status& storage = DaisyStorage::GetStatus();
    serial.SetStorageStatus(storage.mounted,
                            storage.readable,
                            storage.writable,
                            storage.total_bytes,
                            storage.used_bytes,
                            storage.filesystem,
                            storage.last_error);
}

void RefreshStorageStatus() {
    DaisyStorage::Refresh();
    ApplyStorageStatus();
}

void FormatStorage() {
    DaisyStorage::Format();
    ApplyStorageStatus();
}

void EspUartRxCallback(uint8_t* data,
                       size_t size,
                       void* context,
                       UartHandler::Result result) {
    if (result == UartHandler::Result::OK && context != nullptr) {
        static_cast<SerialController*>(context)->QueueUartBytes(data, size);
    }
}

// ==========================================
// USB CDC Receive Callback
// ==========================================
// Called by libDaisy when bytes arrive over USB serial.
void UsbRxCallback(uint8_t* buf, uint32_t* len) {
    serial.QueueUsbBytes(buf, *len);
}

// ==========================================
// Audio Callback
// ==========================================
void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {
    serial.BeginAudioCallback(size);
    router.UpdateExpressionControls(hw.adc.GetFloat(0), hw.adc.GetFloat(1), size);

    for (size_t i = 0; i < size; i++) {
        auto result = router.Process(in[0][i], in[1][i]);
        auto looped = looper.Process(result.out1, result.out2);
        out[0][i] = looped.left;
        out[1][i] = looped.right;
    }

    tempo.Advance(size);
    serial.RecordAudioCallback();
}

// ==========================================
// Main
// ==========================================
int main(void) {
    hw.Init();
    hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
    float sr = hw.AudioSampleRate();

    // Expression inputs 1 and 2 route to Daisy A1 (PA3) and A0 (PC0).
    // The analog front end buffers and scales the 5V-referenced pot wipers.
    AdcChannelConfig expression_adc_config[Router::EXPRESSION_PEDALS];
    expression_adc_config[0].InitSingle(seed::A1, AdcChannelConfig::SPEED_387CYCLES_5);
    expression_adc_config[1].InitSingle(seed::A0, AdcChannelConfig::SPEED_387CYCLES_5);
    hw.adc.Init(expression_adc_config, Router::EXPRESSION_PEDALS, AdcHandle::OVS_32);
    hw.adc.Start();

    tempo.Init(sr);
    looper.Init(sr);

    DaisyStorage::Init();

    // Initialize USB CDC for serial communication
    hw.usb_handle.Init(UsbHandle::FS_INTERNAL);
    System::Delay(500);  // Give USB time to enumerate on the host PC

    UartHandler::Config esp_uart_config;
    esp_uart_config.periph = UartHandler::Config::Peripheral::USART_1;
    esp_uart_config.mode = UartHandler::Config::Mode::TX_RX;
    esp_uart_config.baudrate = 115200;
    esp_uart_config.pin_config.tx = seed::D13; // Physical pin 14 / PB6 / USART1_TX, wire to ESP32 GPIO16 RX
    esp_uart_config.pin_config.rx = seed::D14; // Physical pin 15 / PB7 / USART1_RX, wire from ESP32 GPIO17 TX
    esp_uart.Init(esp_uart_config);

    serial.Init(&router, &tempo, sr, &hw.usb_handle, &esp_uart, &looper);
    serial.SetExpressionReadCallback(ReadExpressionInput);
    ApplyStorageStatus();
    serial.SetStorageRefreshCallback(RefreshStorageStatus);
    serial.SetStorageFormatCallback(FormatStorage);
    serial.StartUartDmaReceive(esp_uart_rx_dma_buffer,
                               sizeof(esp_uart_rx_dma_buffer),
                               EspUartRxCallback,
                               &serial);

    // Register USB receive callback (interrupt-driven)
    hw.usb_handle.SetReceiveCallback(UsbRxCallback, UsbHandle::FS_INTERNAL);

    // Start audio processing
    hw.StartAudio(AudioCallback);

    while (1) {
        serial.ProcessPendingUsb();
        serial.ProcessPendingUart();
        serial.ProcessPendingActions();
    }
}
