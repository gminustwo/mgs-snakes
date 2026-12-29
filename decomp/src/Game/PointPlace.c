#include "Engine/Matrix.h"
#include "Engine/VectorWork.h"
#include "Game/PointPlace.h"

/* Where a point is that is given as seen from a matrix. Its w should be 0: the matrix's place is added to what comes out. */
void PointPlace(Vec4* to, const Matrix* matrix, const Vec4* from) {
    Vec4 start = *from;
    Vec4 way;

    gVuVec = start;
    gVuMatrix = *matrix;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    way = gVuVec;
    to->x = matrix->mRow[3].x + way.x;
    to->y = matrix->mRow[3].y + way.y;
    to->z = matrix->mRow[3].z + way.z;
}
