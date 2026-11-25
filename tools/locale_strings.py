"""Generate an optional C string table from application-local translations."""
import csv
from io import StringIO
import re


LOCALES = ("en", "zh", "ja", "ko")


def read_strings(raw):
    rows = csv.DictReader(StringIO(raw.decode("utf-8-sig"), newline=""), strict=True)
    values = {}
    try:
        if rows.fieldnames != ["key", *LOCALES]:
            raise ValueError("i18n/strings.csv must contain key,en,zh,ja,ko")
        for row in rows:
            if None in row or any(value is None or "\0" in value for value in row.values()):
                raise ValueError("i18n/strings.csv requires five fields without NUL")
            if not re.fullmatch(r"[a-zA-Z_][a-zA-Z0-9_]{0,62}", row["key"]):
                raise ValueError("i18n key must be a C identifier of at most 63 characters")
            key = "STR_" + row["key"].upper()
            if key in values or not row["en"]:
                raise ValueError(f"duplicate i18n key or missing English fallback: {key}")
            values[key] = tuple(row[locale] or row["en"] for locale in LOCALES)
    except csv.Error as error:
        raise ValueError("invalid i18n/strings.csv") from error
    if not values:
        raise ValueError("i18n/strings.csv must have at least one translation key")
    return values


def _c_literal(text):
    return '"' + "".join(
        chr(byte) if 0x20 <= byte <= 0x7e and byte not in (ord('"'), ord('\\'))
        else f"\\{byte:03o}" for byte in text.encode("utf-8")
    ) + '"'


def header(raw):
    values = read_strings(raw)
    return "\n".join([
        "#ifndef TINYRT_APP_STRINGS_H",
        "#define TINYRT_APP_STRINGS_H",
        '#include "tinyrt.h"',
        "typedef enum {",
        *[f"    {key}," for key in values],
        "} tinyrt_string_key_t;",
        "static inline const char *tr(tinyrt_string_key_t key) {",
        "    static const char *const strings[][4] = {",
        *["        {" + ", ".join(map(_c_literal, row)) + "}," for row in values.values()],
        "    };",
        "    if ((unsigned)key >= sizeof(strings) / sizeof(strings[0])) return \"\";",
        "    tinyrt_sys_info_v5_t state = {0};",
        "    if (sys_info(&state, sizeof(state)) != 0 || state.locale > TINYRT_LOCALE_KO)",
        "        return strings[key][TINYRT_LOCALE_EN];",
        "    return strings[key][state.locale];",
        "}",
        "#endif",
        "",
    ])
