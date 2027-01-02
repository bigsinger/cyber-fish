#include <cstdlib>
#define MALLOC_CAP_SPIRAM 2
#define MALLOC_CAP_INTERNAL 4
#define MALLOC_CAP_8BIT 8
extern unsigned psSize,largest;
inline unsigned heap_caps_get_free_size(unsigned flags){return flags & MALLOC_CAP_SPIRAM?psSize: 30000;}
inline unsigned heap_caps_get_largest_free_block(unsigned flags){return largest;}
inline void *heap_caps_calloc(int count,int size,unsigned caps){return calloc(count,size);}
inline void heap_caps_free(void *p){free(p);}
