function [KLS, P, Q] = nk_KLS(S,T)
% =========================================================================
% function [KLS, P, Q] = nk_KLS(S,T)
% =========================================================================
% This functions computes the symmetric KL divergence between two
% one-dimensional distributions following the descriptions of Wang et al.
% Brain and Behaviour, 2016, 6(4): e00448
% _________________________________________________________________________
% (c) Nikolaos Koutsouleris, 03/2021

% Compute kernel-density estimates
[~,Sd] = kde(S); [~,Pd] = kde(T);
% Compute PDFs over the density estimates
s = std(Sd);
t = std(Pd);
P = nm_stdnormal_pdf((Sd-mean(Sd))./s)./s+eps;
Q = nm_stdnormal_pdf((Pd-mean(Pd))./t)./t+eps;
% Compute symmetric KL divergence
D = 0; 
for i=1:numel(P)
    D = D + P(i)*log(P(i)/Q(i)) + Q(i)*log(Q(i)/P(i));
end
% Now take the exponential
KLS = exp(-D);
