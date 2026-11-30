/*
 * inkstand's half that needs no panel, on the chip: a field's text and back, a toast's queue on
 * the clock, a most-recently-used list, and the control socket refusing where there is no
 * AF_UNIX. The nav/ and app/ halves that draw are compiled and linked by this build; drawing them
 * is the application's, with a panel behind it.
 */
#include "inkstand/app/control.h"
#include "inkstand/form/codec.h"
#include "inkstand/nav/toast.h"
#include "inkstand/persist/recent.h"

#include "inkwell/base/time.h"
#include "inkwell/runtime/loop.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static int checks;
static int failed;

static void check(int ok, const char *what) {
    ++checks;
    if (!ok) {
        ++failed;
        printf("FAIL %s\n", what);
    }
}

static bool same_int(const void *entry, const void *wanted, void *context) {
    (void)context;
    return *(const int *)entry == *(const int *)wanted;
}

void app_main(void) {
    /* form/: an identifier to text and back, and a decimal parsed. */
    char text[16];
    inkstand_form_id_text(0x433d1b2cU, '!', text, sizeof text);
    uint32_t id = 0U;
    check(strcmp(text, "!433d1b2c") == 0, "an identifier is written");
    check(inkstand_form_id_parse(text, '!', &id) && id == 0x433d1b2cU, "an identifier reads back");
    int64_t scaled = 0;
    check(inkstand_form_decimal_parse("12.5", 2U, 1000, &scaled) && scaled == 1250,
          "a decimal parses");

    /* nav/: a toast shows, and is gone when its time is up. */
    static struct inkstand_toast toast;
    inkstand_toast_init(&toast);
    const uint64_t now = inkwell_time_monotonic_ms();
    inkstand_toast_set(&toast, now, "saved");
    check(strcmp(toast.text, "saved") == 0, "a toast shows");
    bool gone = false;
    for (uint64_t t = now; t < now + 60000U && !gone; t += 500U) {
        (void)inkstand_toast_tick(&toast, t);
        gone = toast.text[0] == '\0';
    }
    check(gone, "a toast goes");

    /* persist/: the newest is ranked first, and a forgotten one is gone. */
    int entries[4] = {0};
    static struct inkstand_recent recent;
    check(inkstand_recent_init(&recent, entries, sizeof entries[0], 4U, 0U, same_int, NULL) == 0,
          "a recent list opens");
    const int a = 7;
    const int b = 9;
    (void)inkstand_recent_note(&recent, &a);
    (void)inkstand_recent_note(&recent, &b);
    check(inkstand_recent_rank(&recent, &b) == 0 && inkstand_recent_rank(&recent, &a) == 1,
          "the newest is first");
    check(inkstand_recent_forget(&recent, &a) && inkstand_recent_rank(&recent, &a) == -1,
          "a forgotten entry is gone");

    /* app/: no AF_UNIX, so the control socket refuses rather than failing to link. */
    static struct inkwell_loop loop;
    static struct inkstand_control control;
    check(inkwell_loop_init(&loop) == 0, "the loop opens");
    const struct inkstand_control_host host = {0};
    check(inkstand_control_open(&control, &loop, &host, "/x") == -ENOTSUP,
          "the control socket refuses");
    inkstand_control_close(&control);
    inkwell_loop_shutdown(&loop);

    /* Said again every two seconds: the S3's USB console drops what is printed before a host
       has the port open. */
    for (;;) {
        printf("inkstand esp-idf: %d checks, %d failed\n", checks, failed);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
