#ifndef U2_MATRIX_H_
#define U2_MATRIX_H_

#include "srapi.h"

typedef float Matrix[16];

SR_API void matrix_identity(Matrix);
SR_API void matrix_translate(Matrix, float, float);

#endif
