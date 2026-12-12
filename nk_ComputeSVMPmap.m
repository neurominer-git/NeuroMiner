function p_map = nk_ComputeSVMPmap( Y, labels, model)

p       = sum(labels==1)/max(size(labels));
if ~isfield(model,'w')
    w   = model.SVs' * model.sv_coef;
else
    w   = model.w';
end
J       = ones(size(Y,1),1);
K       = Y*Y';
Z       = inv(K)+(inv(K)*J*inv(-J'*inv(K)*J)*J'*inv(K));
C       = Y'*Z;
SD      = sqrt(sum(C.^2,2)*(4*p-4*p^2));
mean_w  = sum(C,2)*(2*p-1);
[err,w,mean_w,SD] = common_size(w,mean_w,SD);
assert(err == 0, 'Analytical p-values require compatible weight and feature dimensions.');
d       = abs(w-mean_w);
p_map   = erfc((d./SD)/sqrt(2));
p_map(SD == 0 & d == 0) = 2;

end