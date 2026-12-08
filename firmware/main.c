/*
 * EE.ELE.250 Microcontrollers Project 2026
 * File: main.c
 * Matches schematic: EE_ELE_250_Project_Schematic
 *
 * Pins:
 *   PD2 (INT0)  ON/OFF pushbutton (U1), active LOW, toggles ON/OFF
 *   PD3 (OC2B)  LED D3, PWM breathing
 *   PB1 (OC1A)  Sounder LS1, square wave
 *   PC1 (ADC1)  Potentiometer RV1
 *   PD0 / PD1   UART to virtual terminal (9600 8N1)
 */

#define F_CPU 16000000UL

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <util/atomic.h>
#include <util/delay.h>

// ---------------- Pins and settings ----------------
#define BUTTON_PIN          PD2
#define LED_PIN             PD3
#define SOUNDER_PIN         PB1
#define POT_CHANNEL         1         // ADC1 = PC1

#define BAUD                9600
#define MYUBRR              (F_CPU / 16 / BAUD - 1)   // 103


#define FREQ_MIN            50
#define FREQ_MAX            1000
#define FREQ_STEP           10
#define POT_THRESHOLD       8
#define DEBOUNCE_MS         20
#define ADC_PERIOD_MS       50
#define LED_PERIOD_MS       10
#define REPORT_PERIOD_MS    2000

// ---------------- Global state ----------------
static volatile uint16_t ms_counter = 0;
static uint16_t current_frequency = 440;
static int16_t  last_pot_value = -1000;

// Button debounce state
static uint8_t  debounced_state = 1;     // 1 = released, 0 = pressed
static uint8_t  candidate_state = 1;
static uint16_t candidate_since = 0;

// =====================================================================
// Time base
// =====================================================================

static uint16_t get_ms(void)
{
    uint16_t t;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        t = ms_counter;
    }
    return t;
}

// =====================================================================
// GPIO and button
// =====================================================================

static void gpio_init(void)
{
    DDRD  &= ~(1 << BUTTON_PIN);             // PD2 input
    PORTD |=  (1 << BUTTON_PIN);             // internal pull-up (R2 also pulls up)

    DDRD  |= (1 << LED_PIN);                 // PD3 LED output
    DDRB  |= (1 << SOUNDER_PIN);             // PB1 sounder output
    DDRC  &= ~(1 << PC1);                    // PC1 ADC input
}

static uint8_t button_low(void)
{
    return !(PIND & (1 << BUTTON_PIN));
}

// Returns 1 once per press (after debounce), 0 otherwise
static uint8_t button_press_event(void)
{
    uint8_t raw = (PIND & (1 << BUTTON_PIN)) ? 1 : 0;
    uint16_t now = get_ms();

    if (raw != candidate_state) {
        candidate_state = raw;
        candidate_since = now;
    } else if ((uint16_t)(now - candidate_since) >= DEBOUNCE_MS
               && raw != debounced_state) {
        debounced_state = raw;
        if (raw == 0) {                      // falling edge = press
            return 1;
        }
    }
    return 0;
}

// Wait until the button is released, then let it settle
static void wait_for_release(void)
{
    while (button_low()) ;
    _delay_ms(DEBOUNCE_MS);
}

// =====================================================================
// UART
// =====================================================================

static void uart_init(void)
{
    UBRR0H = (uint8_t)(MYUBRR >> 8);
    UBRR0L = (uint8_t)MYUBRR;
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);  // 8N1
}

static void uart_send_char(char c)
{
    while (!(UCSR0A & (1 << UDRE0))) ;
    UDR0 = c;
}

static void uart_send_string(const char *s)
{
    while (*s) {
        uart_send_char(*s++);
    }
}

static void uart_send_uint(uint16_t value)
{
    char buf[5];
    int8_t i = 0;

    do {
        buf[i++] = (char)('0' + (value % 10));
        value /= 10;
    } while (value > 0);

    while (i > 0) {
        i--;
        uart_send_char(buf[i]);
    }
}

static uint8_t uart_data_available(void)
{
    return UCSR0A & (1 << RXC0);
}

static char uart_receive_char(void)
{
    return (char)UDR0;
}

// Wait until the last byte has left the shift register
static void uart_flush(void)
{
    while (!(UCSR0A & (1 << UDRE0))) ;
    UCSR0A |= (1 << TXC0);
    while (!(UCSR0A & (1 << TXC0))) ;
}

// =====================================================================
// ADC
// =====================================================================

static void adc_init(void)
{
    ADMUX  = (1 << REFS0) | POT_CHANNEL;     // AVcc reference
    ADCSRA = (1 << ADEN)
           | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);   // prescaler 128
}

static uint16_t adc_read(uint8_t channel)
{
    ADMUX = (ADMUX & 0xF0) | (channel & 0x0F);
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC)) ;
    return ADC;
}

// =====================================================================
// Timer0: 1 ms tick (CTC)
// =====================================================================

static void timer0_init(void)
{
    TCCR0A = (1 << WGM01);
    OCR0A  = 249;                            // 16 MHz / 64 / 250 = 1 kHz
    TIMSK0 = (1 << OCIE0A);
}

static void timer0_start(void)
{
    TCCR0B = (1 << CS01) | (1 << CS00);      // prescaler 64
}

static void timer0_stop(void)
{
    TCCR0B = 0;
}

ISR(TIMER0_COMPA_vect)
{
    ms_counter++;
}

// =====================================================================
// Timer1: square wave on OC1A (PB1)
// =====================================================================

static void timer1_sound_init(void)
{
    TCCR1A = 0;
    TCCR1B = (1 << WGM13) | (1 << WGM12);    // CTC, TOP = ICR1
}

static void sound_start(void)
{
    TCCR1A |= (1 << COM1A0);                 // toggle OC1A on compare match
    TCCR1B |= (1 << CS11);                   // prescaler 8
}

static void sound_stop(void)
{
    TCCR1B &= ~((1 << CS12) | (1 << CS11) | (1 << CS10));
    TCCR1A &= ~(1 << COM1A0);
    PORTB  &= ~(1 << SOUNDER_PIN);
}

// f_out = F_CPU / (2 * 8 * (TOP + 1))
static void set_sound_frequency(uint16_t frequency)
{
    uint16_t top = (uint16_t)((F_CPU / (2UL * 8UL * frequency)) - 1);
    ICR1  = top;
    OCR1A = top / 2;
}

// =====================================================================
// Timer2: LED PWM on OC2B (PD3)
// =====================================================================

static void timer2_led_pwm_init(void)
{
    TCCR2A = (1 << WGM21) | (1 << WGM20);    // fast PWM, TOP = 0xFF
    TCCR2B = 0;
    OCR2B  = 0;
}

static void led_start(void)
{
    TCCR2A |= (1 << COM2B1);                 // non-inverting on OC2B
    TCCR2B  = (1 << CS22);                   // prescaler 64, about 976 Hz PWM
}

static void led_stop(void)
{
    TCCR2B  = 0;
    TCCR2A &= ~(1 << COM2B1);                // disconnect OC2B
    OCR2B   = 0;
    PORTD  &= ~(1 << LED_PIN);               // LED dark
}

// Ramps 0..255..0 in steps of 2 every LED_PERIOD_MS (about 2.5 s per breath)
static void update_breathing_led(void)
{
    static int16_t brightness = 0;
    static int16_t direction  = 2;

    brightness += direction;
    if (brightness >= 255) {
        brightness = 255;
        direction  = -2;
    } else if (brightness <= 0) {
        brightness = 0;
        direction  = 2;
    }
    OCR2B = (uint8_t)brightness;
}

// =====================================================================
// Frequency control (pot and UART share current_frequency)
// =====================================================================

static uint16_t pot_to_frequency(uint16_t raw)
{
    return (uint16_t)(FREQ_MIN + ((uint32_t)raw * (FREQ_MAX - FREQ_MIN)) / 1023UL);
}

static void set_current_frequency(uint16_t f)
{
    if (f < FREQ_MIN) f = FREQ_MIN;
    if (f > FREQ_MAX) f = FREQ_MAX;
    current_frequency = f;
    set_sound_frequency(f);
}

static void handle_uart_input(void)
{
    while (uart_data_available()) {
        char c = uart_receive_char();
        if (c == '+') {
            set_current_frequency(current_frequency + FREQ_STEP);
        } else if (c == '-') {
            set_current_frequency(current_frequency - FREQ_STEP);
        }
    }
}

static void handle_potentiometer(void)
{
    int16_t raw    = (int16_t)adc_read(POT_CHANNEL);
    int16_t change = raw - last_pot_value;

    if (change > POT_THRESHOLD || change < -POT_THRESHOLD) {
        last_pot_value = raw;
        set_current_frequency(pot_to_frequency((uint16_t)raw));
    }
}

static void report_frequency(void)
{
    uart_send_string("frequency is ");
    uart_send_uint(current_frequency);
    uart_send_string(" Hz\r\n");
}

// =====================================================================
// Power states
// =====================================================================

static void enter_on_state(void)
{
    adc_init();
    candidate_state = 1;                     // reset the button filter
    debounced_state = 1;
    candidate_since = get_ms();
    last_pot_value  = -1000;                 // first pot read applies

    timer0_start();
    set_sound_frequency(current_frequency);
    sound_start();
    led_start();
    uart_send_string("Switch on\r\n");
}

// Stops everything and sleeps until the button is pressed again.
// Returns when the system has been woken and turned back ON.
static void enter_off_state(void)
{
    uart_send_string("Switch off\r\n");
    uart_flush();

    sound_stop();
    led_stop();
    timer0_stop();
    ADCSRA &= ~(1 << ADEN);

    // The press that turned us off must end first, or it wakes us at once
    wait_for_release();

    // Low-level INT0 is the wake source in power-down
    EICRA &= ~((1 << ISC01) | (1 << ISC00));
    EIFR   = (1 << INTF0);
    EIMSK |= (1 << INT0);
    set_sleep_mode(SLEEP_MODE_PWR_DOWN);

    while (1) {
        cli();
        if (button_low()) {                  // pressed: wake now
            sei();
            break;
        }
        sleep_enable();
        sei();
        sleep_cpu();
        sleep_disable();
    }

    EIMSK &= ~(1 << INT0);
    _delay_ms(DEBOUNCE_MS);                  // debounce the wake press
    wait_for_release();                      // ignore the rest of the press

    enter_on_state();
}

// INT0 only wakes the CPU
ISR(INT0_vect)
{
}

// =====================================================================
// Main
// =====================================================================

int main(void)
{
    gpio_init();
    uart_init();
    timer1_sound_init();
    timer0_init();
    timer2_led_pwm_init();
    adc_init();
    sei();

    uart_send_string("Sounder controller ready\r\n");
    enter_on_state();

    uint16_t last_adc_ms    = get_ms();
    uint16_t last_led_ms    = last_adc_ms;
    uint16_t last_report_ms = last_adc_ms;

    while (1) {
        if (button_press_event()) {
            enter_off_state();               // sleeps, returns when ON again
            last_adc_ms    = get_ms();
            last_led_ms    = last_adc_ms;
            last_report_ms = last_adc_ms;
            continue;
        }

        handle_uart_input();

        uint16_t now = get_ms();

        if ((uint16_t)(now - last_adc_ms) >= ADC_PERIOD_MS) {
            last_adc_ms = now;
            handle_potentiometer();
        }

        if ((uint16_t)(now - last_led_ms) >= LED_PERIOD_MS) {
            last_led_ms = now;
            update_breathing_led();
        }

        if ((uint16_t)(now - last_report_ms) >= REPORT_PERIOD_MS) {
            last_report_ms = now;
            report_frequency();
        }
    }
}