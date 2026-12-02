# Working design
- CPU register state
- Function frame on the stack (funciton call)
    - All functions return two 8 byte words. (even void, or returning a pointer)
        - sp points to the size of the actual return
        - under the size is the return value
        - if the value returned is > 8 bytes in size, you assume its a pointer to some other location you can copy from?
            - might be missing something here, just an idea, not to be used yet...
    - all the parameters, then the size of the parameters. sp will be pointing to the size of the parameters.
- a funciton has to know how to interperate all this info, fundementally it shouldn't need the size, and the return shouldn't need the size anyways, so I might strip this stuff out.


# Loose Notes
- The imporatnt next thing is figuring out my plan on funciotn calls
- we need to be able to cleanup / return from a funciton
	- know how much space we claimed
- we need to pass parameters

variable number of parameters in

I'll have to put some stuff on the stack, I think the easist thing is to just put it all on the stack. less efficient in real hardware, who cares for this situation.


