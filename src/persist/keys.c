/*
 * A key table, and the two directions it is read in. See keys.h; the keys themselves are the
 * application's.
 */

#include "inkstand/persist/keys.h"
#include "inkwell/base/record_file.h"

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

static bool key_in_range(const struct inkstand_key_table *table, int key) {
    return table != NULL && table->rows != NULL && key > 0 && (size_t)key < table->count;
}

const char *inkstand_key_name(const struct inkstand_key_table *table, int key) {
    return key_in_range(table, key) ? table->rows[key].name : NULL;
}

enum inkstand_key_kind inkstand_key_kind(const struct inkstand_key_table *table, int key) {
    return key_in_range(table, key) ? table->rows[key].kind : INKSTAND_KEY_KIND_PLAIN;
}

/*
 * One unsigned number, and where it stopped.
 *
 * strtoul rather than sscanf because the caller has to know the terminator to tell `name[3]`
 * from `name[3.1]`, and because a number wider than an index can hold should read as a key this
 * build does not know rather than as a wrapped index into it.
 *
 * Both halves of that last part are needed, and which one catches an absurd index depends on the
 * target: where `unsigned long` is 64 bits the range check does it, and where it is 32 - armv7,
 * which is still on the table - strtoul has already saturated at ULONG_MAX and only ERANGE can
 * still tell "4294967295" from a number far past it. Checked the way inkwell_env_int() checks
 * it.
 */
static bool parse_index(const char *text, uint32_t *out, const char **end) {
    if (text == NULL || *text < '0' || *text > '9') {
        return false;
    }
    char *stop = NULL;
    errno = 0;
    const unsigned long value = strtoul(text, &stop, 10);
    if (stop == text || errno == ERANGE || value > UINT32_MAX) {
        return false;
    }
    *out = (uint32_t)value;
    *end = stop;
    return true;
}

/* The first row whose name and kind both match. A name may appear twice with two kinds - a
   count and the rows it counts - so both halves have to agree. */
static int find_key(const struct inkstand_key_table *table, const char *name, size_t length,
                    enum inkstand_key_kind kind) {
    for (size_t i = 1U; i < table->count; ++i) {
        const struct inkstand_key *row = &table->rows[i];
        if (row->name != NULL && row->kind == kind && row->length == length &&
            memcmp(row->name, name, length) == 0) {
            return (int)i;
        }
    }
    return 0;
}

int inkstand_key_lookup(const struct inkstand_key_table *table, const char *text, uint32_t *index,
                        uint32_t *slot) {
    if (index != NULL) {
        *index = 0U;
    }
    if (slot != NULL) {
        *slot = 0U;
    }
    if (table == NULL || table->rows == NULL || text == NULL || text[0] == '\0') {
        return 0;
    }

    const char *bracket = strchr(text, '[');
    if (bracket == NULL) {
        return find_key(table, text, strlen(text), INKSTAND_KEY_KIND_PLAIN);
    }

    const size_t length = (size_t)(bracket - text);
    if (length == 0U) {
        return 0;
    }

    uint32_t parsed_index = 0U;
    const char *after = NULL;
    if (!parse_index(bracket + 1, &parsed_index, &after)) {
        return 0;
    }

    /* `name[3]` is a row; `name[3.1]` is a slot in one. Anything else is neither. */
    enum inkstand_key_kind kind = INKSTAND_KEY_KIND_ROW;
    uint32_t parsed_slot = 0U;
    if (*after == '.') {
        if (!parse_index(after + 1, &parsed_slot, &after)) {
            return 0;
        }
        kind = INKSTAND_KEY_KIND_SLOT;
    }
    if (after[0] != ']' || after[1] != '\0') {
        return 0;
    }

    const int found = find_key(table, text, length, kind);
    if (found == 0) {
        return 0;
    }
    if (index != NULL) {
        *index = parsed_index;
    }
    if (slot != NULL) {
        *slot = parsed_slot;
    }
    return found;
}

/* Every writer funnels through here, so a key that is not in the table writes nothing at all
   rather than a line the loader would skip. */
static int write_key(FILE *file, const struct inkstand_key_table *table, int key) {
    if (file == NULL) {
        return -EINVAL;
    }
    const char *name = inkstand_key_name(table, key);
    if (name == NULL) {
        return -ENOENT;
    }
    fputs(name, file);
    return 0;
}

/* And every writer ends here. The stream's error indicator rather than each call's return,
   because inkwell_record_write_escaped() has none to give and the indicator is what every one
   of these calls sets when it fails. */
static int write_end(FILE *file) {
    fputc('\n', file);
    return ferror(file) ? -EIO : 0;
}

int inkstand_key_vwrite(FILE *file, const struct inkstand_key_table *table, int key,
                        const char *fmt, va_list args) {
    const int rc = write_key(file, table, key);
    if (rc != 0) {
        return rc;
    }
    fputc('=', file);
    vfprintf(file, fmt, args);
    return write_end(file);
}

int inkstand_key_vwrite_row(FILE *file, const struct inkstand_key_table *table, int key,
                            uint32_t index, const char *fmt, va_list args) {
    const int rc = write_key(file, table, key);
    if (rc != 0) {
        return rc;
    }
    fprintf(file, "[%" PRIu32 "]=", index);
    vfprintf(file, fmt, args);
    return write_end(file);
}

int inkstand_key_vwrite_slot(FILE *file, const struct inkstand_key_table *table, int key,
                             uint32_t index, uint32_t slot, const char *fmt, va_list args) {
    const int rc = write_key(file, table, key);
    if (rc != 0) {
        return rc;
    }
    fprintf(file, "[%" PRIu32 ".%" PRIu32 "]=", index, slot);
    vfprintf(file, fmt, args);
    return write_end(file);
}

int inkstand_key_write_text(FILE *file, const struct inkstand_key_table *table, int key,
                            const char *text) {
    const int rc = write_key(file, table, key);
    if (rc != 0) {
        return rc;
    }
    fputc('=', file);
    inkwell_record_write_escaped(file, text);
    return write_end(file);
}

int inkstand_key_write_row_text(FILE *file, const struct inkstand_key_table *table, int key,
                                uint32_t index, const char *text) {
    const int rc = write_key(file, table, key);
    if (rc != 0) {
        return rc;
    }
    fprintf(file, "[%" PRIu32 "]=", index);
    inkwell_record_write_escaped(file, text);
    return write_end(file);
}

int inkstand_key_write_slot_text(FILE *file, const struct inkstand_key_table *table, int key,
                                 uint32_t index, uint32_t slot, const char *text) {
    const int rc = write_key(file, table, key);
    if (rc != 0) {
        return rc;
    }
    fprintf(file, "[%" PRIu32 ".%" PRIu32 "]=", index, slot);
    inkwell_record_write_escaped(file, text);
    return write_end(file);
}
