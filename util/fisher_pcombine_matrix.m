function p_combined = fisher_pcombine_matrix(pvals)
% Combine p-values across columns (e.g., folds) using Fisher's method.
% Input:  pvals [n_components x n_folds] matrix of p-values (can include NaNs)
% Output: p_combined [n_components x 1] vector of combined p-values

    valid = ~isnan(pvals);
    pvals(valid) = max(min(pvals(valid), 1 - 1e-15), 1e-15);
    X2 = -2 * sum(log(pvals), 2, 'omitnan');
    df = sum(valid,2);
    p_combined = nan(size(df));
    keep = df > 0;
    p_combined(keep) = 1 - gammainc(X2(keep)/2, df(keep));
end
