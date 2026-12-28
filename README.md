# c-result

A header-only C17 library inspired by Rust's `Result<T, E>`. Each result holds either a value (`Ok`) or an error (`Err`). The caller decides how to handle errors.

Copy [include/result.h](include/result.h) into your project's include directory.

## Example

```c
#include "result.h"
#include <stdio.h>

define_result(IntResult, int, const char *)

static IntResult digit(char c) {
    if (c < '0' || c > '9') {
        return (IntResult)Err("Expected a digit");
    }
    return (IntResult)Ok(c - '0');
}

static IntResult two_digits(char a, char b) {
    try_result(IntResult, tens, digit(a));
    try_result(IntResult, ones, digit(b));
    return (IntResult)Ok(10 * tens + ones);
}

int main(void) {
    IntResult result = two_digits('4', '2');
    switch (result.tag) {
        case Ok:
            printf("%d\n", result.value);
            return 0;
        case Err:
            fprintf(stderr, "%s\n", result.error);
            return 1;
    }
}
```

`try_result` evaluates its expression once. It binds the value on success or returns the error immediately. Use one call per line inside a block.

## Helpers

- `is_ok(r)` and `is_err(r)` check the tag. Read `r.value` only for `Ok` and `r.error` only for `Err`.
- `IntResult_unwrap_or(r, fallback)` returns the value on success or the fallback on error. The fallback expression always runs.
- `try_result_as(ReturnType, InputType, name, expr)` propagates errors between result types with compatible error payloads.

## Tests

```sh
make test
make sanitize
```
