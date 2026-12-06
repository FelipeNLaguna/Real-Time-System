#include "calculus.h"

int inv_matrix(double matrix_res[2][2], double const matrix_input[2][2]){
    double det = (matrix_input[0][0] * matrix_input[1][1]) - (matrix_input[0][1] * matrix_input[1][0]);
    
    if(det == 0){
        fprintf(stderr, "Det = 0\n");
        return 1;
    }
    
    matrix_res[0][0] = (1/det) * matrix_input[1][1];
    matrix_res[0][1] = (1/det) * (-matrix_input[0][1]);
    matrix_res[1][0] = (1/det) * (-matrix_input[1][0]);
    matrix_res[1][1] = (1/det) * (matrix_input[0][0]);

    return 0;
}