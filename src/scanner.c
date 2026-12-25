#include <string.h>
#include <tree_sitter/alloc.h>
#include <tree_sitter/parser.h>

// The scanner reads cords (`'...'`, `'''...'''`) and tapes (`"..."`, `"""..."""`). It consumes no
// whitespace: the grammar's `Gap` and spaces are significant.

enum TokenType {
    STRING_START,
    STRING_CONTENT,
    STRING_END,
    NULL_BEFORE_CLOSE,
    CARET_BEFORE_NULL,
    CORD_START,
    SLASH_BEFORE_NULL,
};

enum {
    DOUBLE_QUOTE = 1,
    TRIPLE = 2,
};

// Open strings, innermost last. A tape nests another one through `{...}` interpolation, and the
// whole stack must fit the serialization buffer.
typedef struct {
    uint16_t len;
    uint8_t delimiters[TREE_SITTER_SERIALIZATION_BUFFER_SIZE];
} Scanner;

static inline void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

static bool scan_start(Scanner *scanner, TSLexer *lexer, const bool *valid_symbols) {
    int32_t quote = lexer->lookahead;
    bool wanted = valid_symbols[STRING_START] ? quote == '\'' || quote == '"' : quote == '\'';
    if (!wanted || scanner->len >= sizeof(scanner->delimiters)) {
        return false;
    }
    uint8_t delimiter = quote == '"' ? DOUBLE_QUOTE : 0;
    advance(lexer);
    lexer->mark_end(lexer);
    if (lexer->lookahead == quote) {
        advance(lexer);
        if (lexer->lookahead == quote) {
            advance(lexer);
            lexer->mark_end(lexer);
            delimiter |= TRIPLE;
        }
    }
    scanner->delimiters[scanner->len++] = delimiter;
    lexer->result_symbol = valid_symbols[STRING_START] ? STRING_START : CORD_START;
    return true;
}

static void skip_gap_and_comments(TSLexer *lexer) {
    for (;;) {
        while (lexer->lookahead == ' ' || lexer->lookahead == '\n') {
            advance(lexer);
        }
        if (lexer->lookahead != ':') {
            return;
        }
        while (!lexer->eof(lexer) && lexer->lookahead != '\n') {
            advance(lexer);
        }
    }
}

// The `~` of `<a ~>`. The `~>` rune is followed by a gap or `(` and then its hint, a `%` term;
// anything else after `~>` means the `>` closes a tank.
static bool scan_null_before_close(TSLexer *lexer) {
    advance(lexer);
    lexer->mark_end(lexer);
    if (lexer->lookahead != '>') {
        return false;
    }
    advance(lexer);
    lexer->result_symbol = NULL_BEFORE_CLOSE;
    if (lexer->lookahead == ' ') {
        advance(lexer);
        if (lexer->lookahead != ' ' && lexer->lookahead != '\n' && lexer->lookahead != ':') {
            return true;
        }
    } else if (lexer->lookahead == '(') {
        advance(lexer);
    } else if (lexer->lookahead != '\n') {
        return true;
    }
    skip_gap_and_comments(lexer);
    return lexer->lookahead != '%';
}

// The `^` of `a^~b`. It follows its left side directly, where no rune can start.
static bool scan_caret_before_null(TSLexer *lexer) {
    advance(lexer);
    lexer->mark_end(lexer);
    lexer->result_symbol = CARET_BEFORE_NULL;
    return lexer->lookahead == '~';
}

// The first `/` of `/~/`, which the lexer would otherwise read as the start of the `/~` rune.
static bool scan_slash_before_null(TSLexer *lexer) {
    advance(lexer);
    lexer->mark_end(lexer);
    lexer->result_symbol = SLASH_BEFORE_NULL;
    if (lexer->lookahead != '~') {
        return false;
    }
    advance(lexer);
    return lexer->lookahead == '/';
}

// Returns the content before the closing quote or an interpolation, or else the closing quote.
static bool scan_string(Scanner *scanner, TSLexer *lexer) {
    uint8_t delimiter = scanner->delimiters[scanner->len - 1];
    bool is_tape = delimiter & DOUBLE_QUOTE;
    bool is_triple = delimiter & TRIPLE;
    int32_t quote = is_tape ? '"' : '\'';
    bool has_content = false;

    lexer->result_symbol = STRING_CONTENT;
    while (!lexer->eof(lexer)) {
        lexer->mark_end(lexer);
        if (is_tape && lexer->lookahead == '{') {
            return has_content;
        }
        if (lexer->lookahead == quote) {
            unsigned needed = is_triple ? 3 : 1;
            unsigned count = 0;
            while (count < needed && lexer->lookahead == quote) {
                advance(lexer);
                count++;
            }
            if (count == needed) {
                if (!has_content) {
                    lexer->mark_end(lexer);
                    lexer->result_symbol = STRING_END;
                    scanner->len--;
                }
                return true;
            }
        } else if (lexer->lookahead == '\n' && !is_triple) {
            return false;
        } else if (lexer->lookahead == '\\') {
            advance(lexer);
            if (!lexer->eof(lexer)) {
                advance(lexer);
            }
        } else {
            advance(lexer);
        }
        has_content = true;
    }
    return false;
}

bool tree_sitter_hoon_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    Scanner *scanner = (Scanner *)payload;
    // Every symbol is valid at once only during error recovery, where a quote opens a new string.
    bool recovering = valid_symbols[STRING_START] && valid_symbols[STRING_CONTENT];
    if (valid_symbols[STRING_CONTENT] && !recovering && scanner->len > 0) {
        return scan_string(scanner, lexer);
    }
    if (valid_symbols[NULL_BEFORE_CLOSE] && lexer->lookahead == '~') {
        return scan_null_before_close(lexer);
    }
    if (valid_symbols[CARET_BEFORE_NULL] && lexer->lookahead == '^') {
        return scan_caret_before_null(lexer);
    }
    if (valid_symbols[SLASH_BEFORE_NULL] && lexer->lookahead == '/') {
        return scan_slash_before_null(lexer);
    }
    return (valid_symbols[STRING_START] || valid_symbols[CORD_START]) && scan_start(scanner, lexer, valid_symbols);
}

unsigned tree_sitter_hoon_external_scanner_serialize(void *payload, char *buffer) {
    Scanner *scanner = (Scanner *)payload;
    memcpy(buffer, scanner->delimiters, scanner->len);
    return scanner->len;
}

void tree_sitter_hoon_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
    Scanner *scanner = (Scanner *)payload;
    scanner->len = 0;
    if (length > 0 && length <= sizeof(scanner->delimiters)) {
        memcpy(scanner->delimiters, buffer, length);
        scanner->len = length;
    }
}

void *tree_sitter_hoon_external_scanner_create(void) { return ts_calloc(1, sizeof(Scanner)); }

void tree_sitter_hoon_external_scanner_destroy(void *payload) { ts_free(payload); }
