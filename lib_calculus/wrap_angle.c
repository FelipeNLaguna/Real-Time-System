#include <math.h>
#include "calculus.h"

// Return the same angle inside (-pi, pi].
double wrap_angle(double angle){
    return atan2(sin(angle), cos(angle));
}
