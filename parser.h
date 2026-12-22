#ifndef _EMBERBIT_PARSER_H_
#define _EMBERBIT_PARSER_H_

#include "types.h"

struct func_decl;
struct stmt;
struct expr;

enum top_def_type {
    TOP_DEF_IMPORT,
    TOP_DEF_STRUCT,
    TOP_DEF_FUNC,
    TOP_DEF_INTERFACE,
};
struct top_def {
    enum top_def_type type;
    union {
        struct {
            struct {
                const char *part_start, *part_end;
            } *parts;
        } import;
        struct {
            const char *id_start, *id_end;
            struct {
                const char *id_start, *id_end;
                struct type type;
            } *fields;
        } struct_def;
        struct {
            const char *id_start, *id_end;
            struct {
                const char *id_start, *id_end;
                struct type type;
            } *params;
            struct stmt *stmts;
        } func_def;
        struct {
            const char *id_start, *id_end;
            struct func_decl *func_decls;
        } interface_def;
    } u;
};

#endif /* _EMBERBIT_PARSER_H_ */
