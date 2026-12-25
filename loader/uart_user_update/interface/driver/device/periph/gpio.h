#ifndef  __GPIO_H__
#define  __GPIO_H__
#include "typedef.h"
#include "gpio_hw.h"
#include "crossbar_def.h"

// PORT引脚输入输出模式
enum gpio_mode {
    PORT_OUTPUT_LOW = 0,
    PORT_OUTPUT_HIGH = 1,
    PORT_HIGHZ = 2,               //高阻模式

    PORT_INPUT_FLOATING = 0x10,   //浮空输入
    PORT_INPUT_PULLUP_10K = 0x11,
    PORT_INPUT_PULLUP_100K,
    PORT_INPUT_PULLUP_1M,

    PORT_INPUT_PULLDOWN_10K = 0x21,
    PORT_INPUT_PULLDOWN_100K,
    PORT_INPUT_PULLDOWN_1M,

    PORT_KEEP_STATE = 0x30,
};

enum gpio_drive_strength {
    PORT_DRIVE_STRENGT_2p4mA,		///< 最大驱动电流  2.4mA
    PORT_DRIVE_STRENGT_8p0mA,		///< 最大驱动电流  8.0mA
    PORT_DRIVE_STRENGT_24p0mA,		///< 最大驱动电流 24.0mA
    PORT_DRIVE_STRENGT_64p0mA,		///< 最大驱动电流 64.0mA
};

enum gpio_pullup_mode {
    GPIO_PULLUP_DISABLE,
    GPIO_PULLUP_10K,
    GPIO_PULLUP_100K,
    GPIO_PULLUP_1M,
};
enum gpio_pulldown_mode {
    GPIO_PULLDOWN_DISABLE,
    GPIO_PULLDOWN_10K,
    GPIO_PULLDOWN_100K,
    GPIO_PULLDOWN_1M,
};


#define PORT_PIN_0                 ((uint16_t)0x0001)  /* Pin 0 selected    */
#define PORT_PIN_1                 ((uint16_t)0x0002)  /* Pin 1 selected    */
#define PORT_PIN_2                 ((uint16_t)0x0004)  /* Pin 2 selected    */
#define PORT_PIN_3                 ((uint16_t)0x0008)  /* Pin 3 selected    */
#define PORT_PIN_4                 ((uint16_t)0x0010)  /* Pin 4 selected    */
#define PORT_PIN_5                 ((uint16_t)0x0020)  /* Pin 5 selected    */
#define PORT_PIN_6                 ((uint16_t)0x0040)  /* Pin 6 selected    */
#define PORT_PIN_7                 ((uint16_t)0x0080)  /* Pin 7 selected    */
#define PORT_PIN_8                 ((uint16_t)0x0100)  /* Pin 8 selected    */
#define PORT_PIN_9                 ((uint16_t)0x0200)  /* Pin 9 selected    */
#define PORT_PIN_10                ((uint16_t)0x0400)  /* Pin 10 selected   */
#define PORT_PIN_11                ((uint16_t)0x0800)  /* Pin 11 selected   */
#define PORT_PIN_12                ((uint16_t)0x1000)  /* Pin 12 selected   */
#define PORT_PIN_13                ((uint16_t)0x2000)  /* Pin 13 selected   */
#define PORT_PIN_14                ((uint16_t)0x4000)  /* Pin 14 selected   */
#define PORT_PIN_15                ((uint16_t)0x8000)  /* Pin 15 selected   */
#define PORT_PIN_All               ((uint16_t)0xFFFF)  /* All pins selected */
#define IO_GROUP_NUM                16
#define PORT_PIN_MASK              (0x0000FFFFu) /* PIN mask for assert test */


#define GPIOA_INDEX     0
#define GPIOB_INDEX     1
#define GPIOC_INDEX     2
#define GPIOD_INDEX     3
#define GPIOE_INDEX     4
#define GPIOF_INDEX     5
#define GPIOG_INDEX     6
#define GPIOH_INDEX     7
#define GPIOP_INDEX     13
#define GPIOUSB_INDEX   14
#define GPIOR_INDEX     15

#if 0
#define IO_PORT_SPILT(io) ((u32)(io)) / 16, BIT(((u32)(io)) %16)
int gpio_set_mode(enum gpio_port port, u32 pin, enum gpio_mode mode);
int gpio_set_drive_strength(enum gpio_port port, u32 pin, enum gpio_drive_strength drive);
int gpio_read(enum gpio_port port, u32 pin);
int gpio_write(enum gpio_port port, u32 pin, int value);
int gpio_deinit(enum gpio_port port, u32 pin);
#else
#define IO_PORT_SPILT(io) (io)
int gpio_set_mode(u32 pin, enum gpio_mode mode);
int gpio_set_drive_strength(u32 pin, enum gpio_drive_strength drive);
int gpio_read(u32 pin);
int gpio_write(u32 pin, int value);
int gpio_deinit(u32 pin);
#endif


u32 gpio_get_port(const char *p);
const char *gpio_get_name(u32 gpio);













#define     juge_io_port(gpio)  \
    if((gpio) > IO_PORT_MAX){ \
        return -EINVAL; \
    } \




int gpio_hw_port_pin_judge(u32 port, u32 pin);



int gpio_set_spi_func(const u16 *pin, u32 spi_index, u32 read_mode);
int gpio_disable_spi_func(const u16 *pin, u32 spi_index, u32 read_mode);

int gpio_set_uart_func(u32 tx_pin, u32 rx_pin, u32 uart_id);
int gpio_clr_uart_func(u32 tx_pin, u32 rx_pin, u32 uart_id);

int gpio_set_uart_rts_func(u16 pin, u32 uart_id);
int gpio_clr_uart_rts_func(u16 pin, u32 uart_id);

int gpio_set_uart_cts_func(u16 pin, u32 uart_id);
int gpio_clr_uart_cts_func(u16 pin, u32 uart_id);

int gpio_hw_write_port(u32 port, u32 pin, u32 v);
int gpio_hw_set_direction(u32 port, u32 pin, u32 dir);
int gpio_hw_set_die(u32 port, u32 pin, u32 v);
int gpio_hw_set_dieh(u32 port, u32 pin, u32 v);
int gpio_hw_set_pull_up(u32 port, u32 pin, u32 v);
int gpio_hw_set_pull_down(u32 port, u32 pin, u32 v);
int gpio_hw_set_drive_strength(u32 port, u32 pin, u32 v);
__attribute__((always_inline))
static inline int pin_to_offset(u32 pin)
{
    u32 index = (u32)__builtin_ctz(pin);
    if (index > 15) { // io最大15
        return -1;
    }
    return index << 1;
}

JL_PORT_TypeDef *port2gpio_reg(u32 port);

#endif  /*GPIO_H*/
