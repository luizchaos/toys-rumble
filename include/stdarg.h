#ifndef STDARG_H
#define STDARG_H

typedef struct __va_list {
    char gpr;
    char fpr;
    char reserved[2];
    char* input_arg_area;
    char* reg_save_area;
} va_list[1];

#define va_start(ap, last) ((void)(last), __builtin_va_info(&(ap)))
#ifdef __cplusplus
extern "C"
#endif
void* __va_arg(va_list ap, int type);

#define va_arg(ap, type) (*((type*)__va_arg(ap, _var_arg_typeof(type))))
#define va_end(ap) ((void)0)
#define va_copy(to, from) (*(to) = *(from))

#endif
