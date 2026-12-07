#include <math.h>
#include "calculus.h"

// Kinematic model of the robot, eq. (1):
// x_c'   = cos(theta) * u1
// y_c'   = sin(theta) * u1
// theta' = u2
void derivate(const double u[2], const double x[3], double x_der[3]){

    double sin_theta = sin(x[2]);
    double cos_theta = cos(x[2]);

    x_der[0] = cos_theta * u[0];
    x_der[1] = sin_theta * u[0];
    x_der[2] = u[1];
}
