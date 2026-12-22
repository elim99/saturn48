#ifndef ENGINE_H
#define ENGINE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define CPU_HZ 3932160 /* 480 cycles per 8192 Hz tick */
#define LCD_W 131
#define LCD_H 64
#define K_ON 44
#define NUM_KEYS 49
bool eng_load_rom(const uint8_t *data, size_t n, char *err, size_t errn);
bool eng_has_rom(void);
char eng_rom_rev(void);
void eng_cold(void);              /* power-on with empty memory */
void eng_reset(void);             /* CPU reset, memory kept */
void eng_set_clock(int64_t ticks);/* local wall clock, 8192 Hz since year 0 */
void eng_run(int ticks, int mult);/* advance calculator time; mult = CPU speed-up */
void eng_key(int key, bool down);
void eng_queue_key(int key, bool down);
void eng_queue_tap(int key);
int  eng_queue_len(void);
void eng_queue_clear(void);
void eng_release_all(void);
bool eng_key_down(int key);
bool eng_lcd(uint8_t *px);        /* 131*64 bytes 0/1; false when display is off */
unsigned eng_annunciators(void);
int  eng_contrast(void);
bool eng_idle(void);
size_t eng_save(uint8_t *buf, size_t cap);
bool eng_restore(const uint8_t *buf, size_t n);
extern void (*eng_beep_cb)(int hz, int ms);
/* stack access */
bool eng_ready(void);             /* idle at the stack, safe to touch objects */
bool eng_at_stack(void);
bool eng_dup(void);
int  eng_depth(void);
bool eng_push_string(const uint8_t *s, int n);
bool eng_push_real(const char *mant12, int exp10, bool neg);
void eng_first_boot(int64_t clock);
bool eng_push_object(const uint8_t *nibs, int n);
bool eng_import(const uint8_t *file, size_t n, char *err, size_t errn);
int  eng_export(int level, uint8_t *out, size_t cap); /* HPHP48 binary */
int  eng_level_text(int level, char *out, size_t cap); /* HP chars; -1 if not simple */
extern long illegal_count;
#endif
