clc;
clear;
close all;

load('rezultati/model.mat');
G = model.G;
f = model.f;
T = model.Ts;
[Bz, Az] = tfdata(G, 'v');
a = -Az(2);
b = Bz(2);

%Opci oblik regulatora (isti zakon kao na mikroupravljacu):
% v = C x + D [r; y],  w = ogranici(v),  x(k+1) = A x + B [r; y; w],  u = f^-1(w)

%P regulator + unaprijedno djelovanje, ODO 1. reda (Te = 8 ms)
P = odo(0.008, [], T);
KR = (a + P(2))/b;
reg{1} = struct('A', zeros(0), 'B', zeros(0,3), 'C', zeros(1,0), 'D', [KR + 1/dcgain(G), -KR]);
reg{1}.naziv = "P + unaprijedno";

%PI regulator, ODO 2. reda (D2 = 0.5, Te = 20 ms), stanja [w(k-1); e(k-1)]
P = odo(0.02, 0.5, T);
q0 = (P(2) + 1 + a)/b;
q1 = (P(3) - a)/b;
KR_pi = -q1;
TI = T*KR_pi/(q0 - KR_pi);
reg{2} = struct('A', zeros(2), 'B', [0 0 1; 1 -1 0], 'C', [1 q1], 'D', [q0 -q0]);
reg{2}.naziv = "PI";

%LQR s integralnim djelovanjem: x* = [y; xi], xi(k+1) = xi(k) + r(k) - y(k)
A_ = [a 0; -1 1];
b_ = [b; 0];
Q = diag([1 0.02]);
R = 1;
k_ = dlqr(A_, b_, Q, R);
k1 = k_(1);
kn1 = -k_(2);
Kaw = 1/kn1;  %anti-windup: integral se umanji za (w - v)/kn1
reg{3} = struct('A', 1 - Kaw*kn1, 'B', [1, -1 + Kaw*k1, Kaw], 'C', kn1, 'D', [0 -k1]);
reg{3}.naziv = "LQR";

%LQG: model prosiren poremecajem d na ulazu procesa (slucajni hod)
% [y; d](k+1) = [a -b; 0 1] [y; d](k) + [b; 0] w(k)
q = 1; r = 0.3;
sv = 3; sw = 0.5; sd = 2;
k = dlqr(a, b, q, r);
kr = (1 - a)/b + k;

Ak = [a -b; 0 1];
Bk = [b; 0];
c = [1 0];
M = dlqe(Ak, eye(2), c, diag([sw^2 sd^2]), sv^2);  %Kalmanov filtar
K = [-k 1];  %w = kr r - k y^ + d^

reg{4} = struct('A', Ak*(eye(2) - M*c), 'B', [zeros(2,1), Ak*M, Bk], ...
    'C', K*(eye(2) - M*c), 'D', [kr, K*M]);
reg{4}.naziv = "LQG";

%Inverzna staticka karakteristika u = f^-1(w) kao tablica
u_poz = [20:10:90, 100]';
u_neg = -flipud(u_poz);
w_poz = interp1(f.u, f.w, u_poz);
w_neg = interp1(f.u, f.w, u_neg);
w_mali = 5;
tab_w = [w_neg; -w_mali; 0; w_mali; w_poz];
tab_u = [u_neg; f.u0_neg - w_mali/f.K_neg; 0; f.u0_poz + w_mali/f.K_poz; u_poz];

for i = 1:4
    reg{i}.tab_w = tab_w;
    reg{i}.tab_u = tab_u;
    reg{i}.w_min = interp1(f.u, f.w, -100);
    reg{i}.w_max = interp1(f.u, f.w, 100);
    reg{i}.G = G;
    reg{i}.Ts = T;
end

%Polovi zatvorenog kruga
[Am, Bm, Cm] = ssdata(G);
for i = 1:4
    Dy = reg{i}.D(2);
    By = reg{i}.B(:,2);
    Bw = reg{i}.B(:,3);
    A_zk = [Am + Bm*Dy*Cm, Bm*reg{i}.C; (By + Bw*Dy)*Cm, reg{i}.A + Bw*reg{i}.C];
    z = eig(A_zk);
    fprintf('%-16s |z|max = %.3f   polovi: %s\n', reg{i}.naziv, max(abs(z)), mat2str(z.', 3));
end
fprintf('\nP: KR = %.3f\nPI: KR = %.3f, TI = %.1f ms\nLQR: k1 = %.3f, kn+1 = %.3f\n', KR, KR_pi, TI*1000, k1, kn1);
fprintf('LQG: k = %.3f, kr = %.3f, M = [%.3f; %.3f]\n', k, kr, M);

save('rezultati/regulatori.mat', 'reg');

function P = odo(Te, D, T)
%Karakteristicni polinom po optimumu dvostrukog odnosa, diskretiziran (ZOH)
n = numel(D) + 1;
As = zeros(1, n+1);
As(n+1) = 1;
As(n) = Te;
for i = 2:n
    koef = Te^i;
    for j = 2:i
        koef = koef*D(j-1)^(i-j+1);
    end
    As(n+1-i) = koef;
end
[~, P] = c2dm(1, As, T, 'zoh');
end
