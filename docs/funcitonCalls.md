# Working design
| Push order (stack grows up) | Contents | Size |
| --- | --- | --- |
| 1 | Return value and return size | 2 × 8 = 16 bytes |
| 2 | Saved status and registers | 17 × 8 = 136 bytes (16 × 8 = 128) |
| 3 | Parameters and total parameter size | (number of parameters × 8) + 8 bytes |
| 4 | Return address (`sp` at function entry) | 8 bytes |


# Loose Notes
- The imporatnt next thing is figuring out my plan on funciotn calls
- we need to be able to cleanup / return from a funciton
	- know how much space we claimed
- we need to pass parameters

variable number of parameters in

I'll have to put some stuff on the stack, I think the easist thing is to just put it all on the stack. less efficient in real hardware, who cares for this situation.


