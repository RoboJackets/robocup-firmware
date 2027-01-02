#pragma once

#include "power_parser.hpp"
#include "usart.h"
#include "FreeRTOS.h"
#include "stream_buffer.h"
#include "semphr.h"

#define POWER_RX_BUFFER_SIZE 128
#define POWER_UART_TIMEOUT_MS 10

class PowerLink{
    public:
        PowerLink(UART_HandleTypeDef* uart, SemaphoreHandle_t& uart_lock);
         int begin(void);                       // 0 on success, -1 on failure
        int send(void* msg, PowerProtocol::MsgType msg_type); // 0 on success, -1 on failure
        bool receive(TickType_t wait);          // true when a full message is ready
        PowerProtocol::MsgType type(void) const { return _parser.type(); } // type of the last message
        const uint8_t* message(void) const { return _parser.message(); }   // raw bytes of the last message
        void on_rx_byte(void); // call from the UART interrupt only
        void on_error(void);   // call from the UART interrupt only
    private:
        UART_HandleTypeDef* _uart;
        StreamBufferHandle_t _rx_stream;
        PowerProtocol::StreamParser _parser;
        uint8_t _rx_byte;
        uint8_t _seq;
        SemaphoreHandle_t& _lock;
};