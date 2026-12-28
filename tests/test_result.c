#include "result.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Keep checks active in release builds compiled with -DNDEBUG.
#define CHECK(condition)                                                               \
    do {                                                                               \
        if (!(condition)) {                                                            \
            fprintf(stderr, "FAIL  %s (line %d)  %s\n", __func__, __LINE__,            \
                    #condition);                                                       \
            exit(EXIT_FAILURE);                                                        \
        }                                                                              \
    } while (0)

typedef struct {
    int id;
    const char *name;
} User;

typedef struct {
    int code;
    const char *message;
} LookupError;

define_result(IntResult, int, const char *) define_result(DoubleResult, double, int)
    define_result(HalfResult, double, const char *)
        define_result(UserResult, User, LookupError)
            define_result(PointerResult, int *, const char *)

                static void test_ok(void) {
    IntResult result = Ok(42);
    CHECK(result.tag == Ok);
    CHECK(is_ok(result));
    CHECK(!is_err(result));
    CHECK(result.value == 42);
    CHECK(IntResult_unwrap_or(result, -1) == 42);
}

static void test_err(void) {
    const char *message = "Division by zero";
    IntResult result = Err(message);
    CHECK(result.tag == Err);
    CHECK(is_err(result));
    CHECK(!is_ok(result));
    CHECK(result.error == message);
    CHECK(IntResult_unwrap_or(result, -1) == -1);
}

static void test_integer_boundaries(void) {
    const int values[] = {INT_MIN, -1, 0, 1, INT_MAX};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
        IntResult result = Ok(values[i]);
        CHECK(is_ok(result));
        CHECK(result.value == values[i]);
        CHECK(IntResult_unwrap_or(result, 42) == values[i]);
    }
}

static void test_numeric_error(void) {
    DoubleResult success = Ok(0.5);
    DoubleResult failure = Err(0);

    // A zero error code is still an Err. The tag determines the variant.
    CHECK(is_err(failure));
    CHECK(failure.error == 0);
    CHECK(is_ok(success));
    CHECK(success.value == 0.5);
    CHECK(DoubleResult_unwrap_or(failure, -1.5) == -1.5);
}

static void test_struct_payloads(void) {
    User user = {42, "Maksym"};
    User guest = {0, "Guest"};
    LookupError missing = {404, "User not found"};
    UserResult success = Ok(user);
    UserResult failure = Err(missing);

    user.id = 99;
    CHECK(is_ok(success));
    User found = success.value;
    CHECK(found.id == 42);
    CHECK(strcmp(found.name, "Maksym") == 0);

    CHECK(is_err(failure));
    LookupError error = failure.error;
    CHECK(error.code == 404);
    CHECK(strcmp(error.message, "User not found") == 0);
    CHECK(UserResult_unwrap_or(success, guest).id == 42);
    CHECK(UserResult_unwrap_or(failure, guest).id == 0);
}

static void test_pointer_payloads(void) {
    int number = 42;
    PointerResult success = Ok(&number);
    PointerResult empty = Ok(NULL);
    PointerResult failure = Err(NULL);

    CHECK(is_ok(success));
    CHECK(success.value == &number);
    CHECK(is_ok(empty));
    CHECK(PointerResult_unwrap_or(empty, &number) == NULL);
    CHECK(is_err(failure));
    CHECK(failure.error == NULL);
    CHECK(PointerResult_unwrap_or(failure, &number) == &number);
}

static IntResult parse_digit(char c) {
    if (c < '0' || c > '9') {
        return (IntResult)Err("Expected a digit");
    }
    return (IntResult)Ok(c - '0');
}

static void test_function_returns(void) {
    IntResult result = parse_digit('7');
    CHECK(is_ok(result));
    CHECK(result.value == 7);

    result = parse_digit('x');
    CHECK(is_err(result));
    CHECK(strcmp(result.error, "Expected a digit") == 0);
    CHECK(IntResult_unwrap_or(parse_digit('0'), -1) == 0);
    CHECK(IntResult_unwrap_or(parse_digit('x'), -1) == -1);
}

// The caller can recover from an error and keep processing the remaining inputs.
static void test_switch_on_tag(void) {
    const char inputs[] = {'4', 'x', '2'};
    int number = 0;
    size_t errors = 0;
    for (size_t i = 0; i < sizeof inputs; ++i) {
        IntResult result = parse_digit(inputs[i]);
        switch (result.tag) {
        case Ok:
            number = number * 10 + result.value;
            break;
        case Err:
            CHECK(strcmp(result.error, "Expected a digit") == 0);
            ++errors;
            break;
        }
    }
    CHECK(number == 42);
    CHECK(errors == 1);
}

static void test_predicate_expressions(void) {
    IntResult results[] = {Ok(42), Err("missing")};
    IntResult *ptr = results;
    CHECK(is_ok(*ptr));
    CHECK(is_err(*(ptr + 1)));

    size_t i = 0;
    CHECK(is_ok(results[i++]));
    CHECK(i == 1);
    CHECK(is_err(results[i++]));
    CHECK(i == 2);
}

static void test_unwrap_or_single_evaluation(void) {
    // The old macro read results[i++] twice on success and returned 100.
    IntResult results[] = {Ok(42), Ok(100), Err("missing")};
    size_t i = 0;
    int value = IntResult_unwrap_or(results[i++], -1);
    CHECK(i == 1);
    CHECK(value == 42);

    i = 2;
    value = IntResult_unwrap_or(results[i++], -1);
    CHECK(i == 3);
    CHECK(value == -1);
}

static void test_eager_fallback(void) {
    // A function argument is evaluated even when the result is Ok.
    int fallback = 10;
    int value = IntResult_unwrap_or(parse_digit('5'), fallback++);
    CHECK(value == 5);
    CHECK(fallback == 11);
}

// Count evaluations at the call site. An early return must skip the second read.
static IntResult add_two(const IntResult inputs[2], size_t *reads) {
    try_result(IntResult, x, inputs[(*reads)++]);
    try_result(IntResult, y, inputs[(*reads)++]);
    _Static_assert(_Generic((x), int: 1, default: 0), "Expected an int payload");
    return (IntResult)Ok(x + y);
}

static void test_try_success(void) {
    const IntResult inputs[] = {Ok(17), Ok(25)};
    size_t reads = 0;
    IntResult sum = add_two(inputs, &reads);
    CHECK(reads == 2);
    CHECK(is_ok(sum));
    CHECK(sum.value == 42);
}

static void test_try_first_error(void) {
    const IntResult inputs[] = {Err("first"), Err("second")};
    size_t reads = 0;
    IntResult sum = add_two(inputs, &reads);
    CHECK(reads == 1);
    CHECK(is_err(sum));
    CHECK(sum.error == inputs[0].error);
}

static void test_try_second_error(void) {
    const IntResult inputs[] = {Ok(17), Err("second")};
    size_t reads = 0;
    IntResult sum = add_two(inputs, &reads);
    CHECK(reads == 2);
    CHECK(is_err(sum));
    CHECK(sum.error == inputs[1].error);
}

static HalfResult halve(IntResult input) {
    try_result_as(HalfResult, IntResult, n, input);
    _Static_assert(_Generic((n), int: 1, default: 0), "Expected the source value type");
    return (HalfResult)Ok(n / 2.0);
}

static void test_try_as(void) {
    HalfResult result = halve(parse_digit('7'));
    CHECK(is_ok(result));
    CHECK(result.value == 3.5);
    CHECK(HalfResult_unwrap_or(result, -1.0) == 3.5);

    IntResult invalid = parse_digit('x');
    HalfResult failure = halve(invalid);
    CHECK(is_err(failure));
    CHECK(failure.error == invalid.error);
    CHECK(HalfResult_unwrap_or(failure, -1.0) == -1.0);
}

static IntResult literal_result(const char *error) {
    // The Ok and Err expansions each contain a comma.
    try_result(IntResult, x, (IntResult)Ok(42));
    try_result(IntResult, y, (IntResult)Err(error));
    return (IntResult)Ok(x + y);
}

static void test_try_literals(void) {
    const char *message = "literal error";
    IntResult result = literal_result(message);
    CHECK(is_err(result));
    CHECK(result.error == message);
}

static IntResult add_local(IntResult input) {
    // Earlier versions generated x_result as their temporary.
    int x_result = 10;
    try_result(IntResult, x, input);
    return (IntResult)Ok(x_result + x);
}

static void test_try_local_name(void) {
    IntResult result = add_local(parse_digit('3'));
    CHECK(is_ok(result));
    CHECK(result.value == 13);
}

static UserResult rename_user(UserResult input) {
    try_result(UserResult, user, input);
    user.name = "Updated";
    return (UserResult)Ok(user);
}

static void test_try_structs(void) {
    User original = {42, "Maksym"};
    UserResult result = rename_user((UserResult)Ok(original));
    CHECK(is_ok(result));
    CHECK(result.value.id == 42);
    CHECK(strcmp(result.value.name, "Updated") == 0);
    CHECK(strcmp(original.name, "Maksym") == 0);

    LookupError missing = {404, "User not found"};
    UserResult failure = rename_user((UserResult)Err(missing));
    CHECK(is_err(failure));
    CHECK(failure.error.code == missing.code);
    CHECK(failure.error.message == missing.message);
}

static IntResult pointer_is_present(PointerResult input) {
    try_result_as(IntResult, PointerResult, ptr, input);
    return (IntResult)Ok(ptr != NULL);
}

static void test_try_null_payloads(void) {
    IntResult empty = pointer_is_present((PointerResult)Ok(NULL));
    CHECK(is_ok(empty));
    CHECK(empty.value == 0);

    IntResult failure = pointer_is_present((PointerResult)Err(NULL));
    CHECK(is_err(failure));
    CHECK(failure.error == NULL);
}

static void run_test(const char *name, void (*test)(void)) {
    test();
    printf("PASS  %s\n", name);
}

int main(void) {
    run_test("Ok construction and extraction", test_ok);
    run_test("Err construction and extraction", test_err);
    run_test("Integer boundaries", test_integer_boundaries);
    run_test("Double value with integer error", test_numeric_error);
    run_test("Custom value and error structs", test_struct_payloads);
    run_test("Pointers and NULL payloads", test_pointer_payloads);
    run_test("Returning results from functions", test_function_returns);
    run_test("Caller handles an error with switch and continues", test_switch_on_tag);
    run_test("Predicates on expressions", test_predicate_expressions);
    run_test("Single evaluation of unwrap_or input", test_unwrap_or_single_evaluation);
    run_test("Eager fallback evaluation", test_eager_fallback);
    run_test("try_result evaluates each expression once", test_try_success);
    run_test("First error skips the second expression", test_try_first_error);
    run_test("Second error propagates unchanged", test_try_second_error);
    run_test("try_result_as changes the success type", test_try_as);
    run_test("Compound literals survive macro forwarding", test_try_literals);
    run_test("Generated temporary coexists with x_result", test_try_local_name);
    run_test("Propagation with struct values and errors", test_try_structs);
    run_test("Propagation distinguishes Ok(NULL) from Err(NULL)",
             test_try_null_payloads);
    puts("All Result tests passed.");
    return EXIT_SUCCESS;
}
