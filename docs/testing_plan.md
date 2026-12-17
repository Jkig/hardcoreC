Moreso related to getting ready to test the hardware. I think this is a lot harder to get right and know its right via simply reading the code


- How to programatically set this up, so I can do everything on one register, then mix it up...
- I think every permutation of instruc (IDK how to say this, not the combonotiric permutation, but like polynomial)
    - I think I need to have a simpler one, where I manually validate my cmp instruction very deeply and carefully, then I need to utilize that (and some other primatives) to compare it / test the rest of them..
        - Branch to certain failures, then branch to win... set some register to some value and
    - So ex: gp0 needs to be in each part of the add iinstruction, in source a, souce b, and source a for an immediate, as well as a add into a, and one of these having gp0 as a source and result.
- This is good for the sake of the FPGA building -> worst case is, I can vibecode it, because I have verification after this.