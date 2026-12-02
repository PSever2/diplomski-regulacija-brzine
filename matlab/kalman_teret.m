clc;
clear;
close all;

load('rezultati/model.mat');
load('rezultati/kocnica.mat');
load('rezultati/regulatori.mat');
Ts = model.Ts;

%Kalmanov filtar iz LQG regulatora na snimljenim podacima
[Bz, Az] = tfdata(model.G, 'v');
a = -Az(2);
b = Bz(2);
A = [a -b; 0 1];
B = [b; 0];
c = [1 0];
sv = 3; sw = 0.5; sd = 2;
M = dlqe(A, eye(2), c, diag([sw^2 sd^2]), sv^2);

pokusi = ["kocnica_skok", "kocnica_sinus", "kocnica_pravokutni", "kocnica_jaka"];
oznake = ["p", "pi", "lqr", "lqg"];

for j = 1:numel(pokusi)
    figure(j)
    for i = 1:4
        m = load("podaci/zk_" + oznake(i) + "_" + pokusi(j) + ".mat").mjerenje.podaci;
        y = m.brzina;
        w = interp1(reg{4}.tab_u, reg{4}.tab_w, m.u, 'linear', 'extrap');  %w = f(u)

        N = numel(y);
        x = [y(1); 0];
        X = zeros(N, 2);
        for k = 1:N
            x = x + M*(y(k) - c*x);  %korekcija
            X(k,:) = x';
            x = A*x + B*w(k);  %predikcija
        end

        T_kapa = koc.kT*X(:,2)*1000;
        T_model = koc.kT*interp1(koc.kut, koc.d, m.kocnica, 'linear', 'extrap')*1000;
        koci = m.kocnica >= 0.99*max(m.kocnica) & max(m.kocnica) > 0;
        fprintf('%-20s %-16s T^ = %5.1f mNm   model = %5.1f mNm\n', pokusi(j), reg{i}.naziv, ...
            mean(T_kapa(koci)), mean(T_model(koci)));

        subplot(4,1,i)
        plot(m.t, T_kapa, 'b', m.t, T_model, 'r--', 'LineWidth', 1.2)
        grid on
        ylabel('T [mNm]');
        title(reg{i}.naziv);
    end
    xlabel('t [s]');
    legend('Procjena (Kalman)', 'Model kocnice');
end
