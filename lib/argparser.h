#pragma once
#ifndef ARG_PARSER_H
#define ARG_PARSER_H

#include <cstddef>

namespace nargparse {

    const int kNargsZeroOrMore = -1;
    const int kNargsOneOrMore = -2;
    const int kNargsOptional = -3;
    const int kNargsRequired = -4;

    struct FlagEntry;
    struct ArgEntry;

    struct ArgumentParser {
        const char* program_name;
        size_t max_arg_len;

        FlagEntry* flags;
        int flags_count;

        ArgEntry* args;
        int args_count;

        int has_help;
    };

    ArgumentParser CreateParser(const char* program_name, size_t max_arg_len = 128);
    void FreeParser(ArgumentParser& parser);

    void AddFlag(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        bool* storage,
        const char* description,
        bool default_value = false
    );
    
    // int
    void AddArgument(
        ArgumentParser& parser,
        int* storage,
        const char* name,
        int nargs = kNargsOptional,
        bool (*validator)(const int&) = nullptr,
        const char* description = nullptr
    );

    void AddArgument(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        int* storage,
        const char* description = nullptr,
        int nargs = kNargsOptional,
        bool (*validator)(const int&) = nullptr,
        const char* validation_message = nullptr
    );

    // float
    void AddArgument(
        ArgumentParser& parser,
        float* storage,
        const char* name,
        int nargs = kNargsOptional,
        bool (*validator)(const float&) = nullptr,
        const char* description = nullptr
    );

    void AddArgument(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        float* storage,
        const char* description = nullptr,
        int nargs = kNargsOptional,
        bool (*validator)(const float&) = nullptr,
        const char* validation_message = nullptr
    );

    //string
    void AddArgument(
        ArgumentParser& parser,
        char (*storage)[128],
        const char* name,
        int nargs = kNargsOptional,
        bool (*validator)(const char* const&) = nullptr,
        const char* description = nullptr
    );

    void AddArgument(
        ArgumentParser& parser,
        const char* short_name,
        const char* long_name,
        char (*storage)[128],
        const char* description = nullptr,
        int nargs = kNargsOptional,
        bool (*validator)(const char* const&) = nullptr,
        const char* validation_message = nullptr
    );

    void AddHelp(ArgumentParser& parser);

    bool Parse(ArgumentParser& parser, int argc, const char* argv[]);

    int GetRepeatedCount(ArgumentParser& parser, const char* name);

    bool GetRepeated(ArgumentParser& parser, const char* name, int index, int* out_value);
    bool GetRepeated(ArgumentParser& parser, const char* name, int index, float* out_value);
    bool GetRepeated(ArgumentParser& parser, const char* name, int index, const char** out_value);

    void PrintHelp(ArgumentParser& parser);

}

#endif