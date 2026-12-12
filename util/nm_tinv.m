function t = nm_tinv(p,df)
% Student t quantiles for scalar degrees of freedom.
t = nan(size(p),'like',p);
if ~(df > 0 && isfinite(df))
    return
end
central = p >= 0.25 & p <= 0.75;
u = betaincinv(abs(2*p(central)-1),0.5,df/2);
t(central) = sign(p(central)-0.5).*sqrt(df*u./(1-u));
outer = (p >= 0 & p < 0.25) | (p > 0.75 & p <= 1);
v = betaincinv(2*min(p(outer),1-p(outer)),df/2,0.5);
t(outer) = sign(p(outer)-0.5).*sqrt(df*(1-v)./v);
end
