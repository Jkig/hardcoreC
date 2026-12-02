## Some notes:
- how to think about the asm lables and variables.
- is a variable only an address, that I can naively swap into the value portion of an instruction this doens't quite work, because theoredically I shoiuld be able to point to memory past uint32 from the 0x00 address. Therefor branching should be done to only an address held in some register. I think I want asm to look like b print_func, maybe I can only branch to a specific register, and only load and store can deal with addresses?


# stdlib.dasm and stdlib.c are the marginal things for me to work on
- Cleans up the codebase so its easier to focus.
- Then its onto the compiler, starting with something simple, maybe just hello world, then an if statement, then a while... and some math. its actually pretty close.



## Phase 1 COMPLETE
- I can now write legit programs in my assembly language, and run them on my emulated processor. I think this is really cool



## Phase 2 - High level language support
- Basically just the compiler work

Order of operations to implement the c language in
0. basic math stuff?
1. if
2. while
...
function calls
- I can be very inneficient, even thinking of it like a psudo context switch, always easier to optimize something that exists.
	- variables are byte offsets/ sizes from the top of the stack???? IDK
    - think about to go to and return from a function, I don't think it's too bad
	- chop the end of the stack off
	- I think there is one instruction for going to a funciton, the rest of the set up in inserted first, function calls don't exist in dasm
	- jump back to the earlier instruction, only one return value, so  returns are just updating some registers…
	- Set aside some registers to only do this??? still call them gp?

- I don't need an DAG for the functions, recursion is fine
	- Just be able to branch to a function, or referene something in ram / in data seciton. -> if its in a function, there is a set value 
	- I could have everything be done in registers, this is simple, but too restrictive???
	- at what phase to branch to that?
- Data is similar, swap every reference of it to the data
- -> how to use types??
- I think maybe I need readchar?? build the rest out of it?
- Every line starting with `'\t'` is a single instruction. set up to replace each thing with the address I'll write it to, which is just the start.

- make an automated way to test these programs,,, on main, make a syscall for argv/argc, then judge prints. all info is taken on argc argv

## Phase 3 - cleanup, not going to happen
- using the same enums or defines I had in my c code would be nice.. Its kinda lame to be hardcoding all these numbers
