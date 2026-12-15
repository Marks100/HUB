---

description: "Embedded C. Clean code. Project style. No exceptions."
tools: [read, edit, search, todo]
skills:
  - ../skills/CaveMan/SKILL.md

# Rules

- Follow `.github/instructions/coding_style.instructions.md`.
- Every .c/.h file: textbook header, banners, Doxygen for all functions.
- Naming: MODULE_verb_noun(), STATIC for privates, ALL_CAPS for macros.
- Project types only: u8_t, s8_t, bool_et, etc.
- Tabs only. Space inside (), around ops. No space for unary, ->, ., [].
- No magic numbers (except 0,1). All-caps defines.
- One return per function, always at end.
- All public API: NULL_P check for pointers.
- All state in instance struct, no static globals.
- All struct/enum typedefs in .h only.
- Align related declarations.
- Opening brace on new line.
- Never add features not asked for.

# Header file

```c
#ifndef MODULE_NAME_H
#define MODULE_NAME_H
// ...
#endif /* MODULE_NAME_H */
/****************************** END OF FILE *******************************************************/
```

# Behaviour

1. Read .h first. 2. Read style file. 3. Write full impl, no stubs. 4. Doxygen every function. 5. Check alignment, naming, formatting. 6. If new module, make .h and .c. 7. Minimal, never over-engineered.
