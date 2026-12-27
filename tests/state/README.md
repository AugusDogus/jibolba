# The memory of the game against the reference

`tests/state/check.sh` plays the reference's tapes of six levels in the native port, from the start of the program on, and compares the game's memory with the reference's images: at the end of loading, at the first picture, and at the retraces 2000 and 3000. Every difference needs a reason in `known_differences.txt`; one without makes the check fail. It takes about a minute, and two more when the source of the game has changed.

```sh
tests/state/check.sh                            # all six
MOMENTS="loaded f2000" tests/state/check.sh ST1D1      # the images of the reference are listed in $REF/runs/TAPE/dumps.tsv
```

| File | |
|---|---|
| `layouts.py` | reads the debug information of ProDG and of clang and joins the variables, classes and members of both by name: `build/state/table.txt`, and next to it what has no partner |
| `state_table.*` | reads that table |
| `state_compare.*` | the walk through both memories |
| `state_rules.h` | what the declarations do not say: how many elements count, lists of unused records, which member of a union is in use |
| `state_run.cpp` | plays the tape; stands on the script log (`tests/scripts`), which gives the events and the order of the threads |
| `known_differences.txt` | member, kind, when, reason |

## How it compares

- It begins at the variables and follows each pointer on both sides. Two places to which a pointer leads for the first time are one object from then on, and every other pointer to it has to lead to the same place in it. So addresses, sizes and the order in memory may differ. The class of an object comes from its vtable, on both sides.
- The chunks of the disc files are compared by the converter's own list of what became what.
- The images are those of the unfused runs (`reference/README.md`, "Rounding"), in which the console's program rounds as the port does.
- Integers, pointers, texts, functions and classes have to be equal. Decimals are "close" up to 1e-4 of the value or 1e-3; a line with `number<0.25` allows more for one member.
- At the retraces 2000 and 3000 a decimal may also be three times as far away as it went in runs of the console's program whose results were rounded up or down at random (`fN.spread`, made by `reference/spread.py`). The report counts them as "within the spread of rounding": a few hundred values, nearly all in Tak's swinging hair and the bones that hang on it. So "rounding" is no reason for a line in the list: what is larger has another cause.
- Memory that nobody has written is left out. A first run with 205 in all new memory finds it.
- Script cells are followed as pointers.
- Enemies whose first state is old memory on the console are treated as there (`ReadNotBegun` in `state_run.cpp`).

## When it fails

`build/state/TAPE/MOMENT.tsv` has every difference with an example of its path, both values and the address in the image; at its end the pointers to things of unknown type and the blocks whose numbers of elements do not agree. A member that shows up at `loaded` is the most useful one: nothing has been computed for long. If hundreds appear at once, look for the first call that differs with `tests/scripts/run.sh`.

If a member differs because the host now sets it to 0 where the console leaves old memory, add it to the line "set to 0 on the host" after a look at the code. If a repair takes a difference away, `check.sh` says which lines are not needed; a few of them come and go with the addresses of the run.

It does not see: what only `void*` leads to, 2 MB of 19 MB of the heap that no pointer with a type reaches, the inside of images, sounds and display lists, and records in free lists.
