#include <math.h>
#include "calculus.h"

// Return the same angle inside (-pi, pi].
// Used on theta_bar and alpha: the reference theta_r jumps from 2*pi to -2*pi
// at t = 10 s, and without this the pose controller sees a 4*pi error.
double wrap_angle(double angle){
    return atan2(sin(angle), cos(angle));
}
