# Functions against the console's program

`function_run` calls a function of the game twice with the same input: as it is compiled here, and in the console's `main.dol`, which the interpreter of the older app runs (`interpreter/ppc.cpp`). It compares the result, all objects of the test, what the function has allocated and freed, and with a level also what it has found there. No game has to run for it.

```sh
tools/check functions                                                   # everything below; half a minute with a warm build
R="build/native/opt/function_run build/G2FE78/main.dol config/G2FE78/symbols.txt"
$R --known tests/functions/known.txt                                    # all functions
$R --only Matrix3 --input 5                                             # one input, with everything that goes in and comes out
$R --level IMAGE ST1D1 loaded_ST1D1.mem                                 # searches in a level; the memory image is one of the reference's
```

| File | |
|---|---|
| `tests/NAME.cpp` | tests with written input: matrices, curves, shapes, collision, decoders, numbers, texts; `on_level.cpp` needs a level |
| `tests/any_UNIT.cpp` | one line for a function whose arguments can be made up from their types (`Case::Any`) |
| `case.h` | what a test can do; at `Case::Judge` how results are judged |
| `console.h` | the console's side |
| `types.txt`, `console_types.inc` | the classes that tests hand over, and their members on the console; after a change `make_types.sh` |
| `known.txt`, `known_zeros.txt` | functions that differ, with the reason; the second for the run with `--zeros` |

**How results are judged.** Integers and pointers have to be the same, floats within a relative 1e-5. The console's compiler computes in another order and with fused multiplications, so a call may differ by more where numbers cancel or a comparison is close. Then the console's program runs nine more times: without fused multiplications, rounding up, down and towards zero, and with the last bit of its input changed. What lies in the range of those results is counted under `rounding`; anything else is `BAD`.

**A new test.** The quick way is a line `ANY(1, Function)` or `ANY_METHOD(1, Class, Function)`. The number says how many levels of pointers lead to objects before they are null. Integers are 0 to 3 then, so a function that takes them for places in an array reads outside of it: run it once with the sanitizers, and write a `TEST` if it does. A function that calls into the libraries of the console is no candidate: they have no hardware here.

**When it does not compile**, a member or a function has another name: rename it here, and run `make_types.sh`.

With `--zeros` many floats of the input are 0 or equal to each other, so that functions divide 0 by 0, get points on top of each other and edges without a length. The console often decides otherwise about a NaN than the same line of C++ does here (docs/port.md). `known_zeros.txt` has the functions that may differ then.

The comparison itself is tested with `--spoil`, which changes one value after each call: nearly all of these calls have to be bad.

Not compared: bit fields, unions, arrays of classes that are not in `types.txt` (they are named in comments of `console_types.inc`), variables of the program that a test does not name with `Global`, and which of its constants a pointer leads to.
