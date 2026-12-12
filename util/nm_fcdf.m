function p = nm_fcdf(x,a,b)
% F lower-tail probabilities for scalar numerator/denominator degrees of freedom.
p = nan(size(x),'like',x);
if ~(a > 0 && b > 0 && isfinite(a) && isfinite(b))
    return
end
lo = x <= b/a;
z = max(x(lo),0).*(a/b);
p(lo) = betainc(z./(1+z),a/2,b/2);
hi = x > b/a;
p(hi) = 1-betainc(1./(1+x(hi).*(a/b)),b/2,a/2);
end
