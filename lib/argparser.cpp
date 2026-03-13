#include "argparser.h"

#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cctype>

namespace nargparse {

    enum ArgType { ARG_INT = 1, ARG_FLOAT = 2, ARG_STRING = 3 };

    struct FlagEntry {
        const char* short_name;
        const char* long_name;
        bool* storage;
    };

    struct ArgEntry {
        int type;
        const char* short_name;
        const char* long_name;
        const char* name;
        void* storage;
        int nargs;
        bool (*int_validator)(const int&);
        bool (*float_validator)(const float&);
        bool (*string_validator)(const char* const&);
        const char* validation_message;

        int*   int_values;
        int    int_count;
        int    int_capacity;

        float* float_values;
        int    float_count;
        int    float_capacity;

        char** str_values;
        int    str_count;
        int    str_capacity;

        int seen;
    };

    static void* XRealloc(void* p, size_t new_size) {
        if (!p) return std::malloc(new_size);
        return std::realloc(p, new_size);
    }

    static char* XStrDup(const char* s) {
        if (!s) return nullptr;
        size_t n = std::strlen(s);
        char* p = (char*)std::malloc(n + 1);
        if (!p) return nullptr;
        std::memcpy(p, s, n + 1);
        return p;
    }

    static void SafeCopy(void* storage, const char* src, size_t max_len) {
        if (!storage || !src || max_len == 0) return;
        char* dst = (char*)storage;
        size_t slen = std::strlen(src);
        size_t to_copy = (slen < (max_len - 1)) ? slen : (max_len - 1);
        if (to_copy > 0) std::memcpy(dst, src, to_copy);
        dst[to_copy] = '\0';
    }

    ArgumentParser CreateParser(const char* program_name, size_t max_arg_len) {
        ArgumentParser p;
        p.program_name = program_name;
        p.max_arg_len = max_arg_len;
        p.flags = nullptr;
        p.flags_count = 0;
        p.args = nullptr;
        p.args_count = 0;
        p.has_help = 0;
        return p;
    }

    static void FreeArgEntry(ArgEntry* a) {
        if (!a) return;
        if (a->int_values) std::free(a->int_values);
        if (a->float_values) std::free(a->float_values);
        if (a->str_values) {
            for (int i = 0; i < a->str_count; ++i) {
                if (a->str_values[i]) std::free(a->str_values[i]);
            }
            std::free(a->str_values);
        }
        if (a->short_name) std::free((void*)a->short_name);
        if (a->long_name) std::free((void*)a->long_name);
        if (a->name) std::free((void*)a->name);
        if (a->validation_message) std::free((void*)a->validation_message);
    }

    void FreeParser(ArgumentParser& parser) {
        if (parser.flags) {
            for (int i = 0; i < parser.flags_count; ++i) {
                if (parser.flags[i].short_name) std::free((void*)parser.flags[i].short_name);
                if (parser.flags[i].long_name) std::free((void*)parser.flags[i].long_name);
            }
            std::free(parser.flags);
        }
        if (parser.args) {
            for (int i = 0; i < parser.args_count; ++i) {
                FreeArgEntry(&parser.args[i]);
            }
            std::free(parser.args);
        }
        parser.flags = nullptr;
        parser.flags_count = 0;
        parser.args = nullptr;
        parser.args_count = 0;
        parser.has_help = 0;
    }

    void ClearParsedValues(ArgumentParser& parser) {
        if (!parser.args) return;
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (a->int_values) { std::free(a->int_values); a->int_values = nullptr; a->int_count = 0; a->int_capacity = 0; }
            if (a->float_values) { std::free(a->float_values); a->float_values = nullptr; a->float_count = 0; a->float_capacity = 0; }
            if (a->str_values) {
                for (int j = 0; j < a->str_count; ++j) {
                    if (a->str_values[j]) std::free(a->str_values[j]);
                }
                std::free(a->str_values);
                a->str_values = nullptr;
                a->str_count = 0;
                a->str_capacity = 0;
            }
            a->seen = 0;
            if (a->storage) {
                if (a->type == ARG_STRING) ((char*)a->storage)[0] = '\0';
                else if (a->type == ARG_INT) *(int*)a->storage = 0;
                else if (a->type == ARG_FLOAT) *(float*)a->storage = 0.0f;
            }
        }
    }

    static ArgEntry* AppendArg(ArgumentParser& parser) {
        ArgEntry* new_arr = (ArgEntry*)XRealloc(parser.args, sizeof(ArgEntry) * (parser.args_count + 1));
        if (!new_arr) return nullptr;
        parser.args = new_arr;
        ArgEntry* e = &parser.args[parser.args_count];
        std::memset(e, 0, sizeof(ArgEntry));
        parser.args_count += 1;
        return e;
    }

    static FlagEntry* AppendFlag(ArgumentParser& parser, const char* short_name, const char* long_name, bool* storage) {
        parser.flags = (FlagEntry*)XRealloc(parser.flags, sizeof(FlagEntry) * (parser.flags_count + 1));
        FlagEntry* f = &parser.flags[parser.flags_count++];
        f->short_name = short_name ? XStrDup(short_name) : nullptr;
        f->long_name = long_name ? XStrDup(long_name) : nullptr;
        f->storage = storage;
        return f;
    }

    static void InitArgCom(
        ArgEntry* e,
        int type,
        const char* short_name,
        const char* long_name,
        const char* name,
        void* storage,
        int nargs,
        const char* validation_message
    ) {
        std::memset(e, 0, sizeof(ArgEntry));
        e->type = type;
        e->short_name = short_name ? XStrDup(short_name) : nullptr;
        e->long_name = long_name ? XStrDup(long_name) : nullptr;
        e->name = name ? XStrDup(name) : nullptr;
        e->storage = storage;
        e->nargs = nargs;
        e->validation_message = validation_message ? XStrDup(validation_message) : nullptr;
    }

    void AddFlag(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        bool* storage,
        const char*,
        bool default_value
    ) {
        AppendFlag(parser, short_name, long_name, storage);
        if (storage) *storage = default_value;
    }

    void AddArgument(
        ArgumentParser& parser,
        int* storage,
        const char* name,
        int nargs,
        bool (*validator)(const int&),
        const char*
    ) {
        ArgEntry* e = AppendArg(parser);
        if (!e) return;
        InitArgCom(e, ARG_INT, nullptr, nullptr, name, storage, nargs, nullptr);
        e->int_validator = validator;
    }

    void AddArgument(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        int* storage,
        const char* description,
        int nargs,
        bool (*validator)(const int&),
        const char* validation_message
    ) {
        ArgEntry* e = AppendArg(parser);
        if (!e) return;
        const char* group_name = description ? description : long_name;
        InitArgCom(e, ARG_INT, short_name, long_name, group_name, storage, nargs, validation_message);
        e->int_validator = validator;
    }

    void AddArgument(
        ArgumentParser& parser,
        float* storage,
        const char* name,
        int nargs,
        bool (*validator)(const float&),
        const char*
    ) {
        ArgEntry* e = AppendArg(parser);
        if (!e) return;
        InitArgCom(e, ARG_FLOAT, nullptr, nullptr, name, storage, nargs, nullptr);
        e->float_validator = validator;
    }

    void AddArgument(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        float* storage,
        const char* description,
        int nargs,
        bool (*validator)(const float&),
        const char* validation_message
    ) {
        ArgEntry* e = AppendArg(parser);
        if (!e) return;
        const char* group_name = description ? description : long_name;
        InitArgCom(e, ARG_FLOAT, short_name, long_name, group_name, storage, nargs, validation_message);
        e->float_validator = validator;
    }

    void AddArgument(
        ArgumentParser& parser,
        char (*storage)[128],
        const char* name,
        int nargs,
        bool (*validator)(const char* const&),
        const char*
    ) {
        ArgEntry* e = AppendArg(parser);
        if (!e) return;
        InitArgCom(e, ARG_STRING, nullptr, nullptr, name, (void*)storage, nargs, nullptr);
        e->string_validator = validator;
    }

    void AddArgument(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        char (*storage)[128],
        const char* description,
        int nargs,
        bool (*validator)(const char* const&),
        const char* validation_message
    ) {
        ArgEntry* e = AppendArg(parser);
        if (!e) return;
        const char* group_name = description ? description : long_name;
        InitArgCom(e, ARG_STRING, short_name, long_name, group_name, (void*)storage, nargs, validation_message);
        e->string_validator = validator;
    }

    void AddHelp(ArgumentParser& parser) {
        parser.has_help = 1;
        AppendFlag(parser, nullptr, "--help", nullptr);
    }

    void PrintHelp(ArgumentParser& parser) {
        std::printf("Usage: %s", parser.program_name ? parser.program_name : "program");
        if (parser.flags_count > 0)
            std::printf(" [options]");
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (!a->name) continue;
            const char* d = a->name;
            if (a->nargs == kNargsZeroOrMore)     std::printf(" [%s ...]", d);
            else if (a->nargs == kNargsOneOrMore)  std::printf(" <%s ...>", d);
            else if (a->nargs == kNargsOptional)   std::printf(" [%s]", d);
            else if (a->nargs == kNargsRequired)   std::printf(" <%s>", d);
            else { for (int j = 0; j < a->nargs; ++j) std::printf(" <%s>", d); }
        }
        std::printf("\n");

        std::printf("\nOptions:\n");
        for (int i = 0; i < parser.flags_count; ++i) {
            const char* s = parser.flags[i].short_name;
            const char* l = parser.flags[i].long_name;
            if (s && l)       std::printf("  %-6s %s\n", s, l);
            else if (s)       std::printf("  %s\n", s);
            else if (l)       std::printf("  %-6s %s\n", "", l);
        }
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (a->name) continue; 
            const char* type_str = (a->type == ARG_INT) ? "INT" : (a->type == ARG_FLOAT) ? "FLOAT" : "STRING";
            const char* s = a->short_name ? a->short_name : "";
            const char* l = a->long_name ? a->long_name : "";
            std::printf("  %-6s %-18s %s\n", s, l, type_str);
            if (a->validation_message) std::printf("    constraint: %s\n", a->validation_message);
        }

        bool has_positional = false;
        for (int i = 0; i < parser.args_count; ++i)
            if (parser.args[i].name) { has_positional = true; break; }
        if (has_positional) {
            std::printf("\nPositional arguments:\n");
            for (int i = 0; i < parser.args_count; ++i) {
                ArgEntry* a = &parser.args[i];
                if (!a->name) continue;
                const char* type_str = (a->type == ARG_INT) ? "INT" : (a->type == ARG_FLOAT) ? "FLOAT" : "STRING";
                const char* nargs_str;
                if      (a->nargs == kNargsZeroOrMore) nargs_str = "zero or more";
                else if (a->nargs == kNargsOneOrMore)  nargs_str = "one or more";
                else if (a->nargs == kNargsOptional)   nargs_str = "optional";
                else if (a->nargs == kNargsRequired)   nargs_str = "required";
                else                                   nargs_str = "fixed count";
                std::printf("  %-20s %s, %s\n", a->name, type_str, nargs_str);
                if (a->validation_message) std::printf("    constraint: %s\n", a->validation_message);
            }
        }
    }

    static int EnsureIntCapacity(ArgEntry* e) {
        if (e->int_count + 1 > e->int_capacity) {
            int newcap = (e->int_capacity == 0) ? 4 : e->int_capacity * 2;
            int* p = (int*)XRealloc(e->int_values, sizeof(int) * newcap);
            if (!p) return 0;
            e->int_values = p;
            e->int_capacity = newcap;
        }
        return 1;
    }
    static int EnsureFloatCapacity(ArgEntry* e) {
        if (e->float_count + 1 > e->float_capacity) {
            int newcap = (e->float_capacity == 0) ? 4 : e->float_capacity * 2; 
            float* p = (float*)XRealloc(e->float_values, sizeof(float) * newcap);
            if (!p) return 0;
            e->float_values = p;
            e->float_capacity = newcap;
        }
        return 1;
    }
    static int EnsureStrCapacity(ArgEntry* e) {
        if (e->str_count + 1 > e->str_capacity) {
            int oldcap = e->str_capacity;
            int newcap = (oldcap == 0) ? 4 : oldcap * 2;
            char** p = (char**)XRealloc(e->str_values, sizeof(char*) * newcap);
            if (!p) return 0;
            for (int i = oldcap; i < newcap; ++i) p[i] = nullptr;
            e->str_values = p;
            e->str_capacity = newcap;
        }
        return 1;
    }

    static FlagEntry* FindFlag(ArgumentParser& parser, const char* name) {
        if (!name) return nullptr;
        for (int i = 0; i < parser.flags_count; ++i) {
            const char* s = parser.flags[i].short_name;
            const char* l = parser.flags[i].long_name;
            if (s && std::strcmp(s, name) == 0) return &parser.flags[i];
            if (l && std::strcmp(l, name) == 0) return &parser.flags[i];
        }
        return nullptr;
    }
    static ArgEntry* FindArg(ArgumentParser& parser, const char* name) {
        if (!name) return nullptr;
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            const char* s = a->short_name;
            const char* l = a->long_name;
            if (s && std::strcmp(s, name) == 0) return a;
            if (l && std::strcmp(l, name) == 0) return a;
        }
        return nullptr;
    }

    static int IsNegNumber(const char* tok) {
        if (!tok) return 0;
        if (tok[0] != '-') return 0;
        const char* p = tok + 1;
        if (*p == '\0') return 0;
        int digit_found = 0;
        int dot_found = 0;
        if (*p == '+' || *p == '-') ++p;
        while (*p) {
            if (std::isdigit((unsigned char)*p)) digit_found = 1;
            else if (*p == '.' && !dot_found) dot_found = 1;
            else return 0;
            ++p;
        }
        return digit_found;
    }

    static int ParseIntStr(const char* s, int* out) {
        if (!s) return 0;
        char* end = nullptr;
        long v = std::strtol(s, &end, 10);
        if (end == s || *end != '\0') return 0;
        *out = (int)v;
        return 1;
    }
    static int ParseFloatStr(const char* s, float* out) {
        if (!s) return 0;
        char* end = nullptr;
        float v = std::strtof(s, &end);
        if (end == s || *end != '\0') return 0;
        *out = v;
        return 1;
    }
    static bool AddValueToArg(ArgumentParser& parser, ArgEntry* a, const char* val) {
        if (!a) return false;
        a->seen = 1;
        if (a->type == ARG_INT) {
            int v;
            if (!ParseIntStr(val, &v)) return false;
            if (a->int_validator && !a->int_validator(v)) return false;
            if (!(a->nargs == kNargsZeroOrMore || a->nargs == kNargsOneOrMore)) {
                if (a->int_count > 0) return false;
            }
            if (!EnsureIntCapacity(a)) return false;
            a->int_values[a->int_count++] = v;
            if (a->storage && a->int_count > 0) *(int*)a->storage = a->int_values[0];
            return true;
        }
        else if (a->type == ARG_FLOAT) {
            float v;
            if (!ParseFloatStr(val, &v)) return false;
            if (a->float_validator && !a->float_validator(v)) return false;
            if (!(a->nargs == kNargsZeroOrMore || a->nargs == kNargsOneOrMore)) {
                if (a->float_count > 0) return false;
            }
            if (!EnsureFloatCapacity(a)) return false;
            a->float_values[a->float_count++] = v;
            if (a->storage && a->float_count > 0) *(float*)a->storage = a->float_values[0];
            return true;
        }
        else if (a->type == ARG_STRING) {
            size_t len = std::strlen(val);
            if (len >= parser.max_arg_len) return false;
            if (a->string_validator && !a->string_validator(val)) return false;
            if (!(a->nargs == kNargsZeroOrMore || a->nargs == kNargsOneOrMore)) {
                if (a->str_count > 0) return false;
            }
            if (!EnsureStrCapacity(a)) return false;
            char* copy = (char*)std::malloc(len + 1);
            if (!copy) return false;
            std::memcpy(copy, val, len + 1);
            int idx_added = a->str_count;
            a->str_values[idx_added] = copy;
            a->str_count++;
            if (a->storage && idx_added == 0) {
                SafeCopy(a->storage, a->str_values[0], parser.max_arg_len);
            }
            return true;
        }
        return false;
    }

    bool Parse(ArgumentParser& parser, int argc, const char* argv[]) {
        if (!argv) return true;
        ClearParsedValues(parser);

        for (int idx = 1; idx < argc; ++idx) {
            const char* tok = argv[idx];
            if (!tok) continue;
            const char* eq = std::strchr(tok, '=');
            if (eq && tok[0] == '-') {
                size_t namelen = (size_t)(eq - tok);
                char* namebuf = (char*)std::malloc(namelen + 1);
                if (!namebuf) return false;
                std::memcpy(namebuf, tok, namelen);
                namebuf[namelen] = '\0';
                const char* val = eq + 1;
                FlagEntry* f = FindFlag(parser, namebuf);
                if (f) {
                    if (f->storage) *f->storage = true;
                    std::free(namebuf);
                    continue;
                }
                ArgEntry* named = FindArg(parser, namebuf);
                if (named) {
                    bool ok = AddValueToArg(parser, named, val);
                    std::free(namebuf);
                    if (!ok) return false;
                    continue;
                }

                std::free(namebuf);
            }
            if (tok[0] == '-' && !IsNegNumber(tok)) {
                FlagEntry* f = FindFlag(parser, tok);
                if (f) {
                    if (f->storage) *f->storage = true;
                    if (parser.has_help && std::strcmp(tok, "--help") == 0) {
                        PrintHelp(parser);
                        return true;
                    }
                    continue;
                }
                ArgEntry* named = FindArg(parser, tok);
                if (named) {
                    const char* val = nullptr;
                    if (idx + 1 < argc) val = argv[++idx];
                    named->seen = 1;
                    if (!val) {
                        if (named->nargs == kNargsRequired) return false;
                        if (named->type == ARG_STRING && named->storage) ((char*)named->storage)[0] = '\0';
                        else if (named->type == ARG_INT && named->storage) *(int*)named->storage = 0;
                        else if (named->type == ARG_FLOAT && named->storage) *(float*)named->storage = 0.0f;
                        continue;
                    }
                    if (!AddValueToArg(parser, named, val)) return false;
                    continue;
                }
            }
            ArgEntry* pos = nullptr;
            for (int a = 0; a < parser.args_count; ++a) {
                ArgEntry* cand = &parser.args[a];
                if (cand->short_name == nullptr && cand->long_name == nullptr) {
                    if (!cand->seen) { pos = cand; break; }
                    if (cand->nargs == kNargsZeroOrMore || cand->nargs == kNargsOneOrMore) { pos = cand; break; }
                }
            }
            if (!pos) {
                continue;
            }
            if (!AddValueToArg(parser, pos, tok)) return false;
        }

        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (a->nargs == kNargsRequired) {
                int empty = 0;
                if (a->type == ARG_INT) empty = (a->int_count == 0);
                else if (a->type == ARG_FLOAT) empty = (a->float_count == 0);
                else if (a->type == ARG_STRING) empty = (a->str_count == 0);
                if (empty) return false;
            }
            if (a->nargs == kNargsOneOrMore) {
                int empty = 0;
                if (a->type == ARG_INT) empty = (a->int_count == 0);
                else if (a->type == ARG_FLOAT) empty = (a->float_count == 0);
                else if (a->type == ARG_STRING) empty = (a->str_count == 0);
                if (empty) return false;
            }
        }

        return true;
    }

    int GetRepeatedCount(ArgumentParser& parser, const char* name) {
        if (!name) return 0;
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (a->name && std::strcmp(a->name, name) == 0) {
                if (a->type == ARG_INT) return a->int_count;
                if (a->type == ARG_FLOAT) return a->float_count;
                if (a->type == ARG_STRING) return a->str_count;
            }
        }
        return 0;
    }

    bool GetRepeated(ArgumentParser& parser, const char* name, int index, int* out_value) {
        if (!name || !out_value) return false;
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (a->name && std::strcmp(a->name, name) == 0 && a->type == ARG_INT) {
                if (index < 0 || index >= a->int_count) return false;
                *out_value = a->int_values[index];
                return true;
            }
        }
        return false;
    }

    bool GetRepeated(ArgumentParser& parser, const char* name, int index, float* out_value) {
        if (!name || !out_value) return false;
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (a->name && std::strcmp(a->name, name) == 0 && a->type == ARG_FLOAT) {
                if (index < 0 || index >= a->float_count) return false;
                *out_value = a->float_values[index];
                return true;
            }
        }
        return false;
    }

    bool GetRepeated(ArgumentParser& parser, const char* name, int index, const char** out_value) {
        if (!name || !out_value) return false;
        for (int i = 0; i < parser.args_count; ++i) {
            ArgEntry* a = &parser.args[i];
            if (a->name && std::strcmp(a->name, name) == 0 && a->type == ARG_STRING) {
                if (index < 0 || index >= a->str_count) return false;
                *out_value = a->str_values[index];
                return true;
            }
        }
        return false;
    }

}