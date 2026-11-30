% =========================================================================
% FORMAT param = DOR(expected, predicted)
% =========================================================================
% Compute Diagnostic Odds Ratio of classification: 
% DOR = (TP * TN) / (FP * FN) = LR+ / LR-.
% %%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
% (c) Nikolaos Koutsouleris, 06/2024

function param = DOR(expected, predicted)
if isempty(expected), param = []; return; end
sens = SENSITIVITY(expected,predicted);
spec = SPECIFICITY(expected,predicted);
param = ( sens * spec ) / ((100-sens) * (100-spec));