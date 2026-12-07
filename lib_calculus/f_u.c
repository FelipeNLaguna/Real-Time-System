#include "calculus.h"

void f_u(const double u[2], double res[2]){
    res[0] = 0.00431 * u[1] * u[1];
    res[1] = 0.18510 * u[0] * u[1];
}