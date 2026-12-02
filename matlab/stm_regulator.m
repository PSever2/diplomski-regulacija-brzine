function stm_regulator(s, reg)
% Redoslijed parametara isti je kao u strukturi RegParametri (regulator.h)

n_max = 4;
n_tab = 32;

n = size(reg.A, 1);
A = zeros(n_max, n_max); A(1:n, 1:n) = reg.A;
B = zeros(n_max, 3);     B(1:n, :) = reg.B;
C = zeros(1, n_max);     C(1:n) = reg.C;

nt = numel(reg.tab_w);
tab_w = zeros(1, n_tab); tab_w(1:nt) = reg.tab_w;
tab_u = zeros(1, n_tab); tab_u(1:nt) = reg.tab_u;

par = [n, reshape(A', 1, []), reshape(B', 1, []), C, reg.D, reg.w_min, reg.w_max, nt, tab_w, tab_u];

for i = 1:numel(par)
    writeline(s, sprintf('G %d %.9g', i-1, par(i)));
end

%Provjera prijenosa preko zbroja svih parametara
flush(s, 'input');
writeline(s, 'V');
red = "";
while ~startsWith(red, 'V,')
    red = strtrim(readline(s));
end
zbroj_stm = str2double(extractAfter(red, ','))/100;
zbroj = double(sum(single(par)));
if abs(zbroj_stm - zbroj) > 0.05 + 1e-4*abs(zbroj)
    error('Regulator nije ispravno prenesen (STM %.2f, MATLAB %.2f).', zbroj_stm, zbroj);
end
fprintf('Regulator %s poslan (%d parametara)\n', reg.naziv, numel(par));
end
