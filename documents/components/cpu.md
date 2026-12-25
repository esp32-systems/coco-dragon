# The 6809 : `components/cpu6809`

`cpu_execute.h` is included by the machine, after it has said how memory is read and written, so there is no call for each access. `cpu_lines.c` has the lines from outside : IRQ, FIRQ, NMI and HALT.

| | |
| --- | --- |
| `CPUExecute(cpu,cycles)` | Run for that many, or a few more. It says how many |
| `cpu->remaining` | What is left of them, before this instruction : for chips that need the time |
| `CPUBreak(cpu)` | Stop after this instruction |

Each instruction is done at once, then its cycles are counted.

**HALT** : if it is an instruction of its own that halts it, it runs one more. If it is halted from outside, between calls, it doesn't.

`debugger/` is the debugger that Scroll Lock opens : registers, memory, breakpoints and single steps.

`pia6821` is the PIA. Its lines are functions that the machine gives it.
