function nk_make_distance(srcdir,useAVX2)
% Build only the NM distance MEX, in the supplied cfiles directory.
% AVX2 is opt-in: use only on a host known to support AVX2.
arguments
    srcdir (1,1) string
    useAVX2 (1,1) logical = false
end
cfg = mex.getCompilerConfigurations('C++','Selected');
assert(~isempty(cfg),'nm_distance:compiler','Select a C++ compiler with mex -setup C++.');
arch = computer('arch');
switch arch
    case {'win64','glnxa64','maci64'}
        if useAVX2
            isa = ' -mavx2';
        else
            isa = ' -mno-avx -mno-avx2 -mno-fma';
        end
    case 'maca64'
        assert(~useAVX2,'nm_distance:architecture','AVX2 is not supported on Apple Silicon.');
        isa = '';
    otherwise
        error('nm_distance:architecture','Unsupported MATLAB architecture: %s.',arch);
end
if ispc && contains(cfg.Name,'Microsoft','IgnoreCase',true)
    flags = 'COMPFLAGS=$COMPFLAGS /O2 /fp:strict';
    if useAVX2
        flags = [flags ' /arch:AVX2'];
    end
    args = {flags};
else
    flags = ['CXXFLAGS=$CXXFLAGS -std=c++11 -fno-fast-math -ffp-contract=off' isa];
    if ispc
        assert(contains(cfg.Name,'MinGW','IgnoreCase',true),'nm_distance:compiler', ...
            'Unsupported Windows C++ compiler: %s.',cfg.Name);
        % Explicit SIMD is sufficient; avoid auto-vectorised AVX spills on MinGW.
        args = {[flags ' -fno-tree-vectorize']};
    elseif ismac
        args = {flags};
    else
        args = {[flags ' -pthread'],'LDFLAGS=$LDFLAGS -pthread'};
    end
end
oldDir = pwd;
restoreDir = onCleanup(@() cd(oldDir));
cd(srcdir)
clear nm_distance_mex
fprintf('\nCompiling nm_distance_mex: %s, %s, AVX2=%d\n',arch,cfg.Name,useAVX2);
mex('-v','-R2018a','-O','-DNM_DISTANCE_MAX_THREADS=1',args{:}, ...
    '-outdir',pwd,'nm_distance_mex.cpp');
rehash
D = nm_distance_mex([0 0;3 4],[0 0],'euclidean',[]);
assert(isequal(D,[0;5]),'nm_distance:buildSmoke','Compiled distance MEX failed the 3-4-5 smoke test.');
fprintf('Built and loaded: %s\n',which('nm_distance_mex'));
end
