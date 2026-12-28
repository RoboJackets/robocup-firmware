#include "power.hpp"

PowerLink::PowerLink (UART_HandleTypeDef* uart){
    _uart = uart;
    _rx_stream = NULL;
    _rx_byte = 0;
    _seq = 0;
    power_parser_reset(&_parser);
}

int PowerLink::begin(void){
    _rx_stream = xStreamBufferCreate(POWER_RX_BUFFER_SIZE, 1);
    if(_rx_stream == NULL){
        return -1;
    }
    if (HAL_UART_Receive_IT(_uart, &_rx_byte, 1) != HAL_OK){
        return -1;
    }
    return 0;
}

int PowerLink::send(void* msg, uint8_t msg_type){
    uint8_t len = power_msg_finish(msg, msg_type, _seq);
    if (len == 0)
        return -1;
    int status = HAL_UART_Transmit(_uart, (uint8_t *) msg, (uint16_t) len, POWER_UART_TIMEOUT_MS);
    _seq++;
    if (status != HAL_OK){
        return -1;
    }
    return 0;
}

bool PowerLink::receive(TickType_t wait) {
    uint8_t byte;
    while (xStreamBufferReceive(_rx_stream, &byte, 1, wait) == 1) {
        if (power_parser_feed(&_parser, byte)) return true;
        wait = 0; // only sleep for the first byte
    }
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