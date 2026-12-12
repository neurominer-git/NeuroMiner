function D = nm_distance(X,Y,method,param)
% Row distances for the NeuroMiner imputation and synthesis metrics.
% param is the scale vector or covariance matrix; [] selects the sample estimate.
validateattributes(X,{'single','double'},{'real','2d'});
validateattributes(Y,{'single','double'},{'real','2d'});
if size(X,2) ~= size(Y,2)
    error('nm_distance:columnMismatch','Inputs must share the same feature coordinates.');
end
switch method
    case 'seuclidean'
        if isempty(param)
            param = std(X,0,1,'omitnan');
        end
        validateattributes(param,{'single','double'},{'real','vector','numel',size(X,2)});
        param = reshape(param,1,size(X,2));
        if any(param < 0)
            error('nm_distance:scale','Standardized Euclidean scales must be nonnegative.');
        end
    case 'mahalanobis'
        if isempty(param)
            param = cov(X,'omitrows');
        end
        validateattributes(param,{'single','double'},{'real','size',[size(X,2),size(X,2)]});
        if ~issymmetric(param)
            error('nm_distance:covariance','Mahalanobis covariance must be symmetric.');
        end
        param = chol(param);
end
D = nm_distance_mex(X,Y,char(method),param);
nNaN = nnz(isnan(D));
if nNaN > 0
    nDistances = numel(D);
    if nNaN == nDistances
        error('nm_distance:allNaN','All %d %s distances are NaN. Check the data and metric parameters.',nNaN,method);
    end
    warning('nm_distance:partialNaN','%d of %d %s distances are NaN. Check the data and metric parameters.',nNaN,nDistances,method);
end
end
