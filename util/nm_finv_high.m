function x = nm_finv_high(p,a,b)
% F upper-half quantile for the validated scalar probability in Liddell's test.
x = NaN;
if a > 0 && b > 0
    v = betaincinv(1-p,b/2,a/2);
    x = (b/a)*(1-v)./v;
end
end
