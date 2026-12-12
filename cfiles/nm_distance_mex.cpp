#include "mex.h"
#include "nm_distance_core.hpp"
#include <cstring>
#include <stdexcept>

using namespace nm_distance_core;

// The MEX gateway validates raw array storage even when called directly.
static bool realDenseNumeric(const mxArray* a) {
    return (mxIsDouble(a) || mxIsSingle(a)) && !mxIsComplex(a) &&
        !mxIsSparse(a) && mxGetNumberOfDimensions(a) == 2;
}

static Metric metricFrom(const mxArray* arg) {
    char name[32];
    if (!mxIsChar(arg) || mxGetM(arg) != 1 || mxGetString(arg,name,sizeof(name)) != 0)
        mexErrMsgIdAndTxt("nm_distance:metric","Expected a supported metric name.");
    if (std::strcmp(name,"euclidean") == 0) return Metric::Euclidean;
    if (std::strcmp(name,"cityblock") == 0) return Metric::Cityblock;
    if (std::strcmp(name,"seuclidean") == 0) return Metric::Standardized;
    if (std::strcmp(name,"cosine") == 0) return Metric::Cosine;
    if (std::strcmp(name,"hamming") == 0) return Metric::Hamming;
    if (std::strcmp(name,"jaccard") == 0) return Metric::Jaccard;
    if (std::strcmp(name,"mahalanobis") == 0) return Metric::Mahalanobis;
    mexErrMsgIdAndTxt("nm_distance:metric","Unsupported metric: %s",name);
    return Metric::Euclidean; // mexErrMsgIdAndTxt does not return.
}

template<class X, class Y, class D>
static void dispatch(const mxArray* x, const mxArray* y, const mxArray* p, Metric m, mxArray* output) {
    const X* a = static_cast<const X*>(mxGetData(x));
    const Y* b = static_cast<const Y*>(mxGetData(y));
    D* out = static_cast<D*>(mxGetData(output));
    const Size n = mxGetM(x), q = mxGetM(y), d = mxGetN(x);
    if (mxIsSingle(p))
        compute(a,b,static_cast<const float*>(mxGetData(p)),n,q,d,m,out);
    else
        compute(a,b,static_cast<const double*>(mxGetData(p)),n,q,d,m,out);
}

void mexFunction(int nlhs, mxArray* plhs[], int nrhs, const mxArray* prhs[]) {
    if (nrhs != 4 || nlhs != 1)
        mexErrMsgIdAndTxt("nm_distance:arguments","D = nm_distance_mex(X,Y,method,param)");
    const mxArray* x = prhs[0];
    const mxArray* y = prhs[1];
    const mxArray* p = prhs[3];
    if (!realDenseNumeric(x) || !realDenseNumeric(y) || !realDenseNumeric(p) || mxGetN(x) != mxGetN(y))
        mexErrMsgIdAndTxt("nm_distance:input","Expected compatible real dense single/double matrices.");
    const Metric m = metricFrom(prhs[2]);
    const Size d = mxGetN(x);
    if (m == Metric::Standardized && (mxGetM(p) != 1 || mxGetN(p) != d))
        mexErrMsgIdAndTxt("nm_distance:scale","Expected a prepared row scale vector.");
    if (m == Metric::Mahalanobis && (mxGetM(p) != d || mxGetN(p) != d))
        mexErrMsgIdAndTxt("nm_distance:covariance","Expected a prepared Cholesky factor.");
    const bool sx = mxIsSingle(x), sy = mxIsSingle(y);
    plhs[0] = mxCreateNumericMatrix(mxGetM(x),mxGetM(y),sx || sy ? mxSINGLE_CLASS : mxDOUBLE_CLASS,mxREAL);
    // All MATLAB API calls occur on this thread. Workers see only raw data.
    try {
        if (sx && sy) dispatch<float,float,float>(x,y,p,m,plhs[0]);
        else if (sx) dispatch<float,double,float>(x,y,p,m,plhs[0]);
        else if (sy) dispatch<double,float,float>(x,y,p,m,plhs[0]);
        else dispatch<double,double,double>(x,y,p,m,plhs[0]);
    } catch (const std::exception& e) {
        mexErrMsgIdAndTxt("nm_distance:execution","Native distance computation failed: %s",e.what());
    } catch (...) {
        mexErrMsgIdAndTxt("nm_distance:execution","Native distance computation failed.");
    }
}
