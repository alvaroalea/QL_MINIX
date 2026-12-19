/* de: "struct tchars" holds only chars, so GCC gives it alignment 1 and may place it at an
   odd address; its struct copy then uses a 32-bit move and the 68000 takes an address error.
   Force alignment 2 without touching the original sources (used with -include by build_dir.sh). */
#include <sgtty.h>
#define tchars tchars __attribute__((aligned(2)))
