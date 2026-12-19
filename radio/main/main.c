/* ESP32-C5 raw SPI assembly responder. NOT compatible with ESP-Hosted.
 * Default: compact radio. Prototype pin option is for an adapter/bench harness
 * ONLY: the prototype mezzanine power/ground arrangement is incompatible. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_slave.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define RADIO_PROTOTYPE 0
#define PIN_CLK GPIO_NUM_6
#define PIN_MOSI GPIO_NUM_7
#define PIN_MISO GPIO_NUM_2
#define PIN_CS GPIO_NUM_10
#define PIN_HOST GPIO_NUM_9
#if RADIO_PROTOTYPE
#define PIN_HS GPIO_NUM_3
#define PIN_DR GPIO_NUM_4
#define PIN_LED GPIO_NUM_24
#else
#define PIN_HS GPIO_NUM_1
#define PIN_DR GPIO_NUM_0
#define PIN_LED GPIO_NUM_8
#endif
static const char *TAG="RJ_RADIO_TEST";
static void delay_ms(unsigned ms){vTaskDelay(pdMS_TO_TICKS(ms) ? pdMS_TO_TICKS(ms) : 1);}
static bool host_powered(void){return gpio_get_level(PIN_HOST)!=0;}
static void isolate_pin(gpio_num_t p)
{
    gpio_reset_pin(p); gpio_set_direction(p,GPIO_MODE_INPUT); gpio_set_pull_mode(p,GPIO_FLOATING);
}
static void isolate_link(void)
{
    isolate_pin(PIN_HS);isolate_pin(PIN_DR);isolate_pin(PIN_MISO);
    isolate_pin(PIN_CS);isolate_pin(PIN_CLK);isolate_pin(PIN_MOSI);
}
/* Only assert ready after ESP-IDF actually arms the slave peripheral. */
static void post_setup(spi_slave_transaction_t *t)
{
    if(host_powered()) {
        gpio_set_level(PIN_DR,(uintptr_t)t->user!=0U);
        gpio_set_level(PIN_HS,1);
    }
}
static void post_trans(spi_slave_transaction_t *t)
{
    (void)t;gpio_set_level(PIN_HS,0);gpio_set_level(PIN_DR,0);
}
static bool ping_valid(const uint8_t *p)
{
    if(memcmp(p,"PING",4)!=0 || p[12]!=0xA5 || p[13]!=0x5A || p[14]!=0xC3 || p[15]!=0x3C)return false;
    for(unsigned i=0;i<4;i++)if((uint8_t)(p[4+i]^p[8+i])!=0xFF)return false;
    return true;
}
void app_main(void)
{
    gpio_config_t host={.pin_bit_mask=1ULL<<PIN_HOST,.mode=GPIO_MODE_INPUT,.pull_up_en=0,.pull_down_en=0,.intr_type=GPIO_INTR_DISABLE};
    ESP_ERROR_CHECK(gpio_config(&host));
    isolate_link();
    gpio_config_t led={.pin_bit_mask=1ULL<<PIN_LED,.mode=GPIO_MODE_OUTPUT,.intr_type=GPIO_INTR_DISABLE};
    ESP_ERROR_CHECK(gpio_config(&led));gpio_set_level(PIN_LED,0);
    ESP_LOGI(TAG,"Waiting for controlboard power (GPIO9 high)");
    while(!host_powered())delay_ms(20);
    delay_ms(50);
    if(!host_powered()){esp_restart();return;}
    gpio_config_t signals={.pin_bit_mask=(1ULL<<PIN_HS)|(1ULL<<PIN_DR),.mode=GPIO_MODE_OUTPUT,.intr_type=GPIO_INTR_DISABLE};
    ESP_ERROR_CHECK(gpio_config(&signals));gpio_set_level(PIN_HS,0);gpio_set_level(PIN_DR,0);
    spi_bus_config_t bus={.mosi_io_num=PIN_MOSI,.miso_io_num=PIN_MISO,.sclk_io_num=PIN_CLK,.quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=16};
    spi_slave_interface_config_t slave={.spics_io_num=PIN_CS,.mode=3,.queue_size=1,.flags=0,.post_setup_cb=post_setup,.post_trans_cb=post_trans};
    ESP_ERROR_CHECK(spi_slave_initialize(SPI2_HOST,&bus,&slave,SPI_DMA_DISABLED));
    /* External CB pull-up only; never source current through CS into unpowered CB. */
    ESP_ERROR_CHECK(gpio_set_pull_mode(PIN_CS,GPIO_FLOATING));
    ESP_ERROR_CHECK(gpio_set_pull_mode(PIN_CLK,GPIO_FLOATING));
    ESP_ERROR_CHECK(gpio_set_pull_mode(PIN_MOSI,GPIO_FLOATING));
    ESP_ERROR_CHECK(gpio_set_pull_mode(PIN_MISO,GPIO_FLOATING));
    ESP_ERROR_CHECK(gpio_set_drive_capability(PIN_MISO,GPIO_DRIVE_CAP_1));
    ESP_LOGI(TAG,"SPI2 mode 3 armed; no Wi-Fi or ESP-Hosted");
    uint8_t tx[16] __attribute__((aligned(4)))={0};
    uint8_t rx[16] __attribute__((aligned(4)))={0};
    bool pending=false;unsigned pings=0;
    for(;;){
        if(!host_powered())break;
        spi_slave_transaction_t t={.length=128,.tx_buffer=tx,.rx_buffer=rx,.user=(void*)(uintptr_t)pending};
        memset(rx,0,sizeof(rx));
        ESP_ERROR_CHECK(spi_slave_queue_trans(SPI2_HOST,&t,portMAX_DELAY));
        spi_slave_transaction_t *finished=NULL;
        esp_err_t err;
        do {
            err=spi_slave_get_trans_result(SPI2_HOST,&finished, pdMS_TO_TICKS(10) ? pdMS_TO_TICKS(10) : 1);
            if(!host_powered())goto host_lost;
        }while(err==ESP_ERR_TIMEOUT);
        ESP_ERROR_CHECK(err);
        pending=t.trans_len==128 && ping_valid(rx);
        memset(tx,0,sizeof(tx));
        if(pending){
            memcpy(tx,rx,sizeof(tx));memcpy(tx,"PONG",4);
            gpio_set_level(PIN_LED,(++pings)&1U);
            ESP_LOGD(TAG,"PING #%u",pings);
        }
    }
host_lost:
    /* A transaction may still be owned by the driver. Isolate signals then
     * restart instead of freeing an outstanding transaction. This is a bench
     * test, not production-quality hot-unplug or back-power protection. */
    isolate_link();gpio_set_level(PIN_LED,0);esp_restart();
}
