function nk_make(srcdir,useAVX2)
% =========================================================================
% function nk_make(srcdir,useAVX2)
% -------------------------------------------------------------------------
% Inputs:
% srcdir            :       source directory of files (<nm root>/cfiles)
% useAVX2           :       optional true for an AVX2-capable host (default false)
% This function compiles all C files needed for NM
% =========================================================================
% (c) Nikolaos Koutsouleris 01/2017

arguments
    srcdir (1,1) string
    useAVX2 (1,1) logical = false
end

nk_make_distance(srcdir,useAVX2)
cd(srcdir)

    make('sumskipnan.cpp')
    make('fastcorr.cpp')
    make('extrX.cpp')
    make('extrY.cpp')
    make('fdr.cpp')
    make('fdr_1d.cpp')
    make('ftest.cpp')
    make('intpow.cpp')
    make('mean_1d.cpp')
    make('mean_2d.cpp')
    make('pearson.cpp')
    make('spatconst27.cpp')
    make('symbolize.cpp')
    make('enumelem.cpp')
    mex ('fastAUC.cpp')
    mex ('mexWnanMoments.cpp')
    mex ('mexWnanMedianIQR.cpp')
    % Linux: mex -largeArrayDims mexWnanMoments.cpp CXXFLAGS='$CXXFLAGS -fopenmp' LDFLAGS='$LDFLAGS -fopenmp'
    % Windows: mex -largeArrayDims mexWnanMoments.cpp COMPFLAGS="$COMPFLAGS /openmp" LINKFLAGS="$LINKFLAGS /openmp"
end

function make(funcname)

try
    fprintf('\nCompiling: %s\n',funcname)
    mex(funcname);
catch
    warning('\nCompiling of %s failed!',funcname)
end

end
