/* For tools/dostest.sh: a careless program. It points INT 66h 64 KB into its own memory and
 * exits without putting it back, so the vector points into whatever DOS loads there next:
 * PetiteGUI. As some real PCs have, when an earlier program didn't tidy up. */
#include <dos.h>
#include <i86.h>
#include <stdlib.h> /* _psp */

int main(void)
{
    _dos_setvect(0x66, (void (__interrupt __far *)(void))MK_FP(_psp + 0x1000, 0));
    return 0;
}
