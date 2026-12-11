
#ifndef U2_RESOURCE_H
#define U2_RESOURCE_H

#include "srapi.h"

SR_API unsigned char *load_image(char *, int *, int *);
SR_API void free_image(unsigned char *);

#endif
