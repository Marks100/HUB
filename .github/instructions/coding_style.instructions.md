---
applyTo: "**/*.c,**/*.h"
---

# MAXRX Coding Style Rules
All rules below are mandatory. Apply every one without exception to every `.c` and `.h` file.

---

## .c File Structure (sections in this order)
```c
/*! \file
*               Author: mstewart
*   \brief      MODULE_NAME module
*/
/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "MODULE.h"
#define STDC_MODULE_ID  STDC_MOD_MODULE_NAME

/***************************************************************************************************
**                              Data declarations and definitions                                 **
***************************************************************************************************/
/* All STATIC file-scope variables declared here */

/***************************************************************************************************
**                              Private Function Prototypes                                       **
***************************************************************************************************/

/***************************************************************************************************
**                              Public Functions                                                  **
***************************************************************************************************/

/***************************************************************************************************
**                              Private Functions                                                 **
***************************************************************************************************/

/****************************** END OF FILE *******************************************************/
```

---

## Naming

| Item | Rule | Example |
|---|---|---|
| Public function | `MODULE_verb_object()` — ALL_CAPS prefix | `NRF24_init()`, `BTN_MGR_get_state()` |
| Private function | `module_verb_object()` — all lowercase + `STATIC` | `nrf24_set_config()` |
| File-scope variable | `descriptor_s` suffix + `STATIC`, declared in Data section | `STATIC u8_t counter_s;` |
| Local variable | snake_case; pointer gets `_p` suffix | `u8_t* data_p` |
| Instance variable | `name_instance_s` | `NRF24_instance_st nrf24_rx_instance_s;` |
| Enum type | `MODULE_descriptor_et` | `MODE_MGR_mode_et` |
| Enum value | `MODULE_DESCRIPTOR_VALUE` ALL_CAPS | `MODE_MGR_MODE_STARTUP` |
| Struct type | `MODULE_descriptor_st` | `NRF24_config_st` |
| Function pointer member | `action_func_p` suffix | `void (*spi_cs_func_p)(low_high_et state);` |
| Macro / define | `MODULE_DESCRIPTOR` ALL_CAPS | `#define HAL_I2C_TIMEOUT_LOOPS (100000U)` |

- All `typedef struct` / `typedef enum` definitions go in the **`.h` file only** — never in `.c`.
- Module assertion ID: `#define STDC_MODULE_ID  STDC_MOD_MODULE_NAME`

---

## Data Types

Always use project types. Never use `int`, `unsigned int`, `short`, `long`, `bool`, `true`, `false`.

| Use | Never |
|---|---|
| `u8_t` `u16_t` `u32_t` `u64_t` | `unsigned int`, `short`, `long` |
| `s8_t` `s16_t` `s32_t` `s64_t` | `int` |
| `bool_et` with `TRUE` / `FALSE` | `bool`, `true`, `false` |
| `pass_fail_et` — `PASS` / `FAIL` | |
| `low_high_et` — `LOW` / `HIGH` | |
| `disable_enable_et` — `DISABLE_` / `ENABLE_` | |

---

## Formatting

- Tabs for indentation (not spaces).
- Space **inside** all parentheses: `function( arg )`, `if( cond )`, `for( i = 0U; ... )`.
- Space around binary operators (`a + b`, `x == y`); no space for unary (`!flag`, `~mask`, `*ptr`).
- No space around `->` and `.`; no space between array name and bracket: `array[index]`.
- No space in casts: `(u8_t)value`.
- Unsigned numeric literals must carry suffix: `0U`, `10U`, `0xFFU`. Hex uppercase: `0xDEADBEEF`.
- Comments `/* */` only — never `//`.
- No magic numbers — always use a named `#define` (bare `0` and `1` are the only exceptions).

### Maximum Nesting Depth — 3 Levels
No function may exceed **3 levels of nesting** inside its body. Count each `if`/`else`/`for`/`while`/`switch` block as one level.
```c
/* CORRECT — 3 levels max */
void MODULE_tick( MODULE_instance_st* inst_p )
{
    if( inst_p != NULL_P )                 /* level 1 */
    {
        if( inst_p->state == ACTIVE )      /* level 2 */
        {
            if( inst_p->counter > LIMIT )  /* level 3 — stop here */
            {
                module_handle_limit( inst_p );
            }
        }
    }
}

/* WRONG — 4 levels */
void MODULE_tick( MODULE_instance_st* inst_p )
{
    if( inst_p != NULL_P )                 /* level 1 */
    {
        if( inst_p->state == ACTIVE )      /* level 2 */
        {
            if( inst_p->counter > LIMIT )  /* level 3 */
            {
                if( inst_p->flag == TRUE ) /* level 4 — TOO DEEP ❌ */
                {
                }
            }
        }
    }
}
```
When deeper logic is needed, extract it into a `STATIC` private helper function.

### CRITICAL — Single Return, NO EXCEPTIONS
Every function (void or non-void) must have exactly **one** `return` at the very end. No early returns.
```c
/* CORRECT */
u8_t MODULE_get_status( MODULE_instance_st* inst_p )
{
    u8_t status = 0U;
    if( inst_p != NULL_P )
    {
        status = inst_p->status;
    }
    return( status );
}

void MODULE_process( MODULE_instance_st* inst_p )
{
    if( inst_p != NULL_P )
    {
        inst_p->counter++;
    }
}

/* WRONG */
void MODULE_process( MODULE_instance_st* inst_p )
{
    if( inst_p == NULL_P ) { return; }  /* ❌ early return */
    inst_p->counter++;
}
```

---

## Doxygen — Required on Every Public Function
```c
/*!
****************************************************************************************************
*
*   \brief         One-line summary
*
*   \author        MS
*
*   \param[in]     param_name    Description
*   \param[out]    result_p      Description
*   \param[in,out] data_p        Description
*
*   \return        none  (or describe return values)
*
*   \note          Optional extra detail
*
***************************************************************************************************/
```
`\warning`, `\pre`, `\post`, `\see` are optional — include only when needed.

---

## Comments
- `/* */` style only — never `//`.
- Suppress unused-parameter warnings with `(void)param_name;`.

---

## Instance-Based Architecture
- No static global state inside driver modules.
- All state lives in a caller-owned instance struct passed as the first parameter (`inst_p`).
- Hardware access goes through a function-pointer table inside the instance struct.

---

## Hardware Abstraction
Hardware control functions are stored as function pointers in a `MODULE_func_table_st` struct (suffix `_func_p` on each member) and accessed via `instance_p->func_table_p->action_func_p()`.

---

## Error Handling
- Check all pointer parameters in public API functions with `if( ptr != NULL_P )`. Use `NULL_P` not `NULL`.
- Use `STDC_assert()` for internal invariant checks.
- Return types: use `pass_fail_et`, `bool_et`, or a module-specific enum — never bare `int`.
- No dynamic memory allocation (`malloc`/`free`). All buffers are statically allocated or caller-supplied.

---

## Header File Rules
- Header guard: `#ifndef MODULE_NAME_H` / `#define MODULE_NAME_H` / `#endif /* MODULE_NAME_H multiple inclusion guard */`
- End with `/****************************** END OF FILE *******************************************************/`
- All `typedef struct` and `typedef enum` definitions go in the `.h` — never in `.c`.
- Public function prototypes in `.h`; private (`STATIC`) functions only in `.c`.

---

## Other Rules
- Configuration: `typedef struct` in `.h`; initialise with designated initialisers in `integration_stubs.c`.
- Timing: `DWT_delay_us()` for µs delays; timer-based for ms+ delays.
- Bit manipulation: use named mask `#define`s; always `(1U << BIT)` with `U` suffix.
- Buffer functions: always accept length alongside pointer; clamp to max before use.
- Use `const` pointer when callee will not modify the data.

---

## Canonical Module Example
```c
/*! \file
*               Author: mstewart
*   \brief      Example Driver Module
*/
/***************************************************************************************************
**                              Includes                                                          **
***************************************************************************************************/
#include "EXAMPLE.h"

/* Module Identification for STDC_assert functionality */
#define STDC_MODULE_ID STDC_MOD_EXAMPLE

/***************************************************************************************************
**                              Data declarations and definitions                                 **
***************************************************************************************************/
/* Instance-based: no static globals */

/***************************************************************************************************
**                              Private Function Prototypes                                       **
***************************************************************************************************/
STATIC void example_internal_function( EXAMPLE_instance_st* instance_p );

/***************************************************************************************************
**                              Public Functions                                                  **
***************************************************************************************************/

void EXAMPLE_init( EXAMPLE_instance_st* instance_p, const EXAMPLE_config_st* config_p )
{
    STDC_assert( instance_p != NULL_P );
    STDC_assert( config_p != NULL_P );
    
    /* Initialize instance state */
    instance_p->state = EXAMPLE_STATE_IDLE;
    instance_p->channel = config_p->default_channel;
}

void EXAMPLE_tick( EXAMPLE_instance_st* instance_p )
{
    STDC_assert( instance_p != NULL_P );
    
    /* Periodic processing */
    if( instance_p->state == EXAMPLE_STATE_ACTIVE )
    {
        example_internal_function( instance_p );
    }
}

/***************************************************************************************************
**                              Private Functions                                                 **
***************************************************************************************************/

STATIC void example_internal_function( EXAMPLE_instance_st* instance_p )
{
    /* Internal implementation */
    instance_p->counter++;
}

/****************************** END OF FILE *******************************************************/
```

## Keywords and Qualifiers

- Always `STATIC` (uppercase) — never `static`. Defined in `COMPILER_defs.h` as `static` for production and empty for test builds (exposes symbols for unit testing).
- Always `INLINE` (uppercase) — never `inline`. Defined in `COMPILER_defs.h`.
- MCAL header inline accessors: `STATIC INLINE uint32_t MODULE_GetReg( void ) { return( ... ); }`
