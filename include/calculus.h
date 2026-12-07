#ifndef CALCULUS_H
#define CALCULUS_H

#include <stdio.h>

extern void derivate(const double u[2], const double x[3], double x_der[3]);
extern void next_x(double x[3], const double pre_x[3], const double x_der[3], const double dt);
extern int inv_matrix(double matrix_res[2][2], double const matrix_input[2][2]);
extern void f_u(const double u[2], double res[2]);
extern double wrap_angle(double angle);

#endif
