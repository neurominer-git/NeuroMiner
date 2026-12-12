function [R,P] = nm_corr(X,Y,method,rows)
% Cross-column correlation; explicit missing-data policy.
if size(X,1) ~= size(Y,1)
    error('nm_corr:rowMismatch','Inputs must have the same number of observations.');
end
if nargout > 1 && strcmp(method,'spearman')
    [R,P] = corr(X,Y,'Type','Spearman','Rows',rows);
    return
end
mx = true(1,size(X,1));
if strcmp(rows,'complete')
    mx = (~any(isnan(X),2) & ~any(isnan(Y),2)).';
end
my = mx;
ix = ones(size(X,2),1);
iy = ones(size(Y,2),1);
if strcmp(rows,'pairwise') && (any(isnan(X(:))) || any(isnan(Y(:))))
    % Group identical observation masks; rank after joint deletion.
    [mx,~,ix] = unique(~isnan(X).','rows');
    [my,~,iy] = unique(~isnan(Y).','rows');
end
R = nan(size(X,2),size(Y,2),'like',X);
if nargout > 1
    P = R;
end
for i = 1:size(mx,1)
    a = ix == i;
    for j = 1:size(my,1)
        b = iy == j;
        keep = mx(i,:) & my(j,:);
        n = sum(keep);
        if n < 2
            continue
        end
        A = X(keep,a);
        B = Y(keep,b);
        if strcmp(method,'spearman')
            A = nm_tiedrank(A);
            B = nm_tiedrank(B);
        end
        A(:,all(A == A(1,:),1)) = NaN;
        B(:,all(B == B(1,:),1)) = NaN;
        A = A - mean(A,1);
        B = B - mean(B,1);
        A = A ./ sqrt(sum(A.^2,1));
        B = B ./ sqrt(sum(B.^2,1));
        r = A.' * B;
        r(r > 1) = 1;
        r(r < -1) = -1;
        R(a,b) = r;
        if nargout > 1 && n > 2
            valid = ~isnan(r);
            r(valid) = betainc(1-r(valid).^2,(n-2)/2,0.5);
            P(a,b) = r;
        end
    end
end
end
