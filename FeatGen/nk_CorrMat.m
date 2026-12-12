function [C, N, T, P, Pfdr ] = nk_CorrMat(Y,G,type)

[m1,n1] = size(Y);
[m2,n2] = size(G);
if m1~=m2
    error('Y and G must have same number of observations! Check your inputs!')
end
if ~exist('type','var')
    type = 'pearson';
end
Pfdr=[];
if strcmp(type,'pearson') && ~isempty(which('fastcorr'))
    type = 'pearson_fast';
end
% Remove rows with Nan [if you don't want this, you may consider imputing
% data before running this script]

C = zeros(n2,n1); T = zeros(n2,n1); P = zeros(n2,n1); N = P;

for i=1:n2
    for j=1:n1
        
        tY = Y(:,j);
        tG = G(:,i);
        
        ix = ~isnan(tY) & ~isnan(tG);
        tY = tY(ix); tG = tG(ix);
        N(i,j) = sum(ix);
        
        switch type
            case 'pearson'
                c = corrcoef(tY,tG);
                C(i,j) = c(1,2);
            case 'pearson_fast'
                C(i,j) = fastcorr(tY,tG);
            case 'spearman'
                if nargout >= 4
                    [C(i,j),P(i,j)] = nm_corr(tY,tG,'spearman','all');
                else
                    C(i,j) = nm_corr(tY,tG,'spearman','all');
                end 
            case 'spearman_fast'
                [C(i,j),P(i,j)] = spear(tY,tG);
        end
        if nargout > 1 && any(strcmp(type,{'pearson','pearson_fast'}))
            [T(i,j),P(i,j)] = pvalPearson(C(i,j),m1);
        end
    end
end

if nargout == 5
     [~,~,~, Pfdr] = fdr_bh(P,0.05);
end

function [t,p] = pvalPearson(rho, n)
%PVALPEARSON Tail probability for Pearson's linear correlation.
t = rho.*sqrt((n-2)./(1-rho.^2)); % +/- Inf where rho == 1
    try
        p = 2*spm_Tcdf(-abs(t),n-2);
    catch
        p= NaN;
    end
