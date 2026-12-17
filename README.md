## How to explore the project (start by trying it out)
- I'll be working on a presentation for my website: https://www.derekleroux.com/home
- See src/Dereks_Assembly.h for the assembly languages this processor can run
- to understand how this whole thing works, see src/processor.h, then src/processor.c


# How to test it out 
## Assembler
```bash
g++ -std=c++23 src/Assembler.cc src/Assembler_helpers.c -o assembler $(pkg-config --cflags --libs absl_flat_hash_map absl_statusor)
```

## Build the processor emulator
```bash
gcc src/processor.c src/implementInstructions.c src/Assembler_helpers.c src/os_like_stuff.c -o proc
```

## Build a binary
```bash
./assembler testFiles/EchoBack.dasm -o echo
```

## Run a program "echo" on the emulator
```bash
./proc echo
```


## Run a program in debug mode to see what the processor is doing:
```bash
./proc echo --debug
```
- Press `P` then <enter> to see the registers, see the code for other supported commands

## Use dasm in interactively
```bash
./proc --dasm
.>>mov gp1, 7
```
- Prepend `>>` to the instruction you want to execute
- you can also use debug commands



## Run a binary on hardware over serial
- (no hardware implements this yet)
Install pyserial with `python3 -m pip install pyserial`, then run:
```bash
python3 src/shell_to_hw.py SERIAL_PORT echo
```

### To use the emulator instead instead of hardware, rebuild `proc` as above and run:
- The point of this is to test the above, with our easier to test and easier to accept as good software implementation of the CPU. If you are trying to use the software implementation, using it direction is.. the same, and simpler for the user.
```bash
python3 src/emulate_hardware.py ./proc
```
In another terminal, use the printed port as `SERIAL_PORT` in the command above.

### (this is where a digital logic firmware person can step straight in and have some fun!)
- See docs/hw_and_shell_to_hw.png

# Background of the project

## All pieces of the project
- my own limited ISA and assembly language
- an assembler to turn this assembly into a binary file
- a compiler (real C to assembly for my ISA)
- An emulator to run this binary on
- A debugger
- Automated testsing for a file or for a set of files
    - The same C source file is compiled by gcc and ran on my PC, compiled.
    - Either case can take input fron stdin and output to stdout
    - I think I'll also end up allowing it to take argc argv


## Wanna join in on the fun?
#### If you want to do software
- On the software side, I think the software piece I'm least interseted in, which is surprising, is the compiler (lots of people are especially insterested here), c code -> dasm, I may be open to working on this with someone

#### If you want to do Firmware
- I think it would be an awesome firmware project to implement this in FPGA.
    - I'm not a purist about what IP blocks you are bringing in from open source or whatever
    - this is truely RISC, only ~30 operations from 18 instructions, and sevearal could remove/ consolodated easilly (ex leftshift and rightshift are special cases of multiplication)
    - Similarly, an easy copy past block could make all immediates reduce to src, for a hidden value register, we don't care about preformance much, so you could get to 16 just there.
    - It would be awesome to be able to over real serial copy a program into ram, then say start, and have I/O to a real terminal

## My motivation: Sometimes I get the itch to write some of these really cool things
I wasn't intending to spend time on this, just have a quarentine to get it thorugh my fingers, but it's captured my interest more the more I've worked.
I'm jumping in the deep end before reading the textbook/ manual, but will go for inspiration here or there in the moment.
