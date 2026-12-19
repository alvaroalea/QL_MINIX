#include <sys/types.h>
#define htobe32(x) (x)
#define be32toh(x) (x)
#define htobe16(x) (x)
#define be16toh(x) (x)
#define htole32(x) ((((x)&0xffUL)<<24)|(((x)&0xff00UL)<<8)|(((x)>>8)&0xff00UL)|(((x)>>24)&0xffUL))
#define le32toh(x) htole32(x)
