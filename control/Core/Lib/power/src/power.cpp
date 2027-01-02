#include "power.hpp"

PowerLink::PowerLink (UART_HandleTypeDef* uart, SemaphoreHandle_t& uart_lock) : _lock(uart_lock) {
    _uart = uart;
    _rx_stream = NULL;
    _rx_byte = 0;
    _seq = 0;
}

int PowerLink::begin(void) {
    if (_rx_stream == NULL) 
        _rx_stream = xStreamBufferCreate(POWER_RX_BUFFER_SIZE, 1);
    if (_lock == NULL || _rx_stream == NULL) 
        return -1;

    if (HAL_UART_Receive_IT(_uart, &_rx_byte, 1) != HAL_OK) 
        return -1;
    return 0;
}

int PowerLink::send(void* msg, PowerProtocol::MsgType msg_type) {
    if (_lock == NULL) 
        return -1;
    if (xSemaphoreTake(_lock, pdMS_TO_TICKS(POWER_UART_TIMEOUT_MS)) != pdTRUE) 
        return -1;

    int result = -1;
    uint8_t len = PowerProtocol::finish_message(msg, msg_type, _seq);
    if (len != 0) {
        if (HAL_UART_Transmit(_uart, (uint8_t *)msg, len, POWER_UART_TIMEOUT_MS) == HAL_OK) result = 0;
        _seq++;
    }

    xSemaphoreGive(_lock);
    return result;
}

bool PowerLink::receive(TickType_t wait) {
    if (_parser.next()) return true; // one may already be waiting

    uint8_t byte;
    bool got_byte = false;
    while (xStreamBufferReceive(_rx_stream, &byte, 1, got_byte ? 0 : wait) == 1) {
        got_byte = true; // only sleep for the first byte
        _parser.push(byte);
        if (_parser.next()) return true;
    }

    // Nothing arrived the whole time, so skip anything that was cut off
    if (!got_byte && wait > 0) return _parser.next(true);
    return false;
}

void PowerLink::on_rx_byte(void){
    BaseType_t woken = pdFALSE;
    xStreamBufferSendFromISR(_rx_stream, &_rx_byte, 1, &woken);
    HAL_UART_Receive_IT(_uart, &_rx_byte, 1); // ask for the next byte
    portYIELD_FROM_ISR(woken);
}

void PowerLink::on_error(void){
    HAL_UART_Receive_IT(_uart, &_rx_byte, 1); // prevents overrun error shutting down reception
}