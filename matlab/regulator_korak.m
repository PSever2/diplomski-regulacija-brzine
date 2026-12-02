function [u, w, x] = regulator_korak(reg, x, r, y)
% Isti zakon kao Regulator_Korak na mikroupravljacu (regulator.c)

v = reg.C*x + reg.D*[r; y];
w = min(max(v, reg.w_min), reg.w_max);
x = reg.A*x + reg.B*[r; y; w];
u = interp1(reg.tab_w, reg.tab_u, w, 'linear');
end
