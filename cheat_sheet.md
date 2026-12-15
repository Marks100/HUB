Make Automatic Variables Cheat Sheet

=========================================

1. $@ — The target
Expands to the name of the current target.

Example:
main.o: main.c
	$(CC) -c main.c -o $@

-----------------------------------------

2. $< — First prerequisite
Expands to the first dependency in the rule.

Example:
main.o: main.c
	$(CC) -c $< -o $@

-----------------------------------------

3. $^ — All prerequisites (deduplicated)
Expands to all prerequisites, duplicates removed.

Example:
app: main.o utils.o drivers.o
	$(CC) $^ -o $@

-----------------------------------------

4. $+ — All prerequisites (keep duplicates)
Preserves duplicates and order.

Example:
app: a.o b.o a.o
	$(CC) $+ -o $@

-----------------------------------------

5. $? — Newer prerequisites
Only prerequisites newer than target.

Example:
libfoo.a: a.o b.o c.o
	ar rcs $@ $?

-----------------------------------------

6. $* — Stem (pattern rules)
The matched part of the filename.

Example:
%.o: %.c
	@echo $*

-----------------------------------------

7. $(@D) — Target directory
Directory part of the target.

Example:
build/main.o: src/main.c
	@mkdir -p $(@D)
	$(CC) -c $< -o $@

-----------------------------------------

8. $(@F) — Target filename
Filename without directory.

-----------------------------------------

9. $(<D) — First prerequisite directory
10. $(<F) — First prerequisite filename

-----------------------------------------

11. $(^D) — All prerequisite directories
12. $(^F) — All prerequisite filenames

-----------------------------------------

Quick Summary:

$@  = target
$<  = first prerequisite
$^  = all prerequisites (deduped)
$+  = all prerequisites (with duplicates)
$?  = newer prerequisites
$*  = stem

Useful Path Variants:
$(@D), $(@F), $(<D), $(<F), $(^D), $(^F)

-----------------------------------------

Embedded Examples:

Object build:
$(OBJDIR)/%.o: $(SRCDIR)/%.c
	@mkdir -p $(@D)
	arm-none-eabi-gcc -c $< -o $@

Link:
firmware.elf: startup.o main.o can.o
	arm-none-eabi-gcc $^ -T linker.ld -o $@

Convert ELF to BIN:
firmware.bin: firmware.elf
	arm-none-eabi-objcopy -O binary $< $@

-----------------------------------------

Practical Tips:
- Use $@ for output
- Use $< for single input rules
- Use $^ for linking
- Use $(@D) for build folder creation

