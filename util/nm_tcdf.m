function p = nm_tcdf(x,df)
% Student t lower-tail probabilities for scalar degrees of freedom.
p = nan(size(x),'like',x);
if ~(df > 0 && isfinite(df))
    return
end
if df == 1
    p = atan2(ones(size(x),'like',x),-x)/pi;
    return
end
central = abs(x) <= sqrt(df);
u = x(central).^2;
p(central) = 0.5*betainc(u./(df+u),0.5,df/2,'upper');
outer = ~central & ~isnan(x);
p(outer) = 0.5*betainc((sqrt(df)./hypot(sqrt(df),x(outer))).^2,df/2,0.5);
pos = x > 0;
p(pos) = 1-p(pos);
end
