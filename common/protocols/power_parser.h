#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "crc32.h"
#include "uart_power.h"

#define POWER_MSG_MAX_LEN sizeof(POWER_STATUS_MSG) //longest message in uart_power

enum POWER_PARSER_STATE {
    PARSE_MAGIC_1, // waiting for 0x52
    PARSE_MAGIC_2, // waiting for 0x4A
    PARSE_TYPE, // next byte is msg_type
    PARSE_BODY, // collecting everything after msg_type
};

typedef struct POWER_PARSER {
    uint8_t state; //one of POWER_PARSER_STATE
    uint8_t buf[POWER_MSG_MAX_LEN]; //message so far
    uint8_t count; //bytes stored in buf
    uint8_t expected; //expected length of message
} POWER_PARSER;

//expected message length in bytes based on msg type (0 if type is unknown)
static inline uint8_t power_msg_len(uint8_t msg_type){
    switch(msg_type){
        case POWER_PING:
            return sizeof(POWER_PING_MSG);
        case POWER_TEMP:
            return sizeof(POWER_TEMP_MSG);
        case POWER_SHUTDOWN_OK:
            return sizeof(POWER_SHUTDOWN_OK_MSG);
        case POWER_SHUTDOWN_HARD:
            return sizeof(POWER_SHUTDOWN_HARD_MSG);
        case POWER_INIT_ACK:
            return sizeof(POWER_INIT_ACK_MSG);
        case POWER_FAULT_ACK:
            return sizeof(POWER_FAULT_ACK_MSG);
        case POWER_PONG:
            return sizeof(POWER_PONG_MSG);
        case POWER_STATUS:
            return sizeof(POWER_STATUS_MSG);
        case POWER_SHUTDOWN_REQ:
            return sizeof(POWER_SHUTDOWN_REQ_MSG);
        case POWER_INIT:
            return sizeof(POWER_INIT_MSG);
        case POWER_FAULT:
            return sizeof(POWER_FAULT_MSG);
        default:
            return 0;
    }
}

//Go back to looking for start of a message (PARSE_MAGIC1)
static inline void power_parser_reset(POWER_PARSER *p){
    p->state = PARSE_MAGIC_1;
    p->count = 0;
}

static inline bool power_parser_feed(POWER_PARSER *p, uint8_t byte){
    switch(p->state){
        case PARSE_MAGIC_1:
            if (byte == 0x52){
                p->buf[p->count] = byte;
                p->count++;
                p->state = PARSE_MAGIC_2;
            }
            break;
        case PARSE_MAGIC_2:
            if (byte == 0x4A){
                p->buf[p->count] = byte;
                p->count++;
                p->state = PARSE_TYPE;
            } else if (byte == 0x52){
                break;
            } else {
                power_parser_reset(p);
            }
            break;
        case PARSE_TYPE:{
            uint8_t m_len = power_msg_len(byte);
            if (m_len == 0){
                power_parser_reset(p);
            } else {
                p->buf[p->count] = byte;
                p->count++;
                p->expected = m_len;
                p->state = PARSE_BODY;
            }
            break;
        }
        case PARSE_BODY:
            p->buf[p->count] = byte;
            p->count++;
            if (p->count == p->expected){
                uint8_t data_len = p->expected - sizeof(uint32_t); // everything except the CRC
                uint32_t received;
                memcpy(&received, &p->buf[data_len], sizeof(received)); // last 4 bytes
                bool ok = (crc32(p->buf, data_len) == received);
                power_parser_reset(p); // ready for the next message, good or bad
                return ok;
            }
            break;
    }
    return false;
}

//Fills in magic, type, seq, and checksum. Returns the length to send (0 if tyoe is unknown)
static inline uint8_t power_msg_finish(void *msg, uint8_t msg_type, uint8_t seq){
    uint8_t len = power_msg_len(msg_type);
    if (len == 0)
        return 0;
    uint8_t *b = (uint8_t *)msg;
    b[0] = 0x52;
    b[1] = 0x4A;
    b[2] = msg_type;
    b[3] = seq;
    uint8_t data_len = len - sizeof(uint32_t);
    uint32_t crc = crc32(b, data_len);
    memcpy(&b[data_len], &crc, sizeof(crc));
    return len;
}