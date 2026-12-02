clc;
clear;
close all;

Ts = 0.002;
snimi = false;  %true = novi pokus na postavu

%Pobudni signal: stepenice za staticku karakteristiku, PRBS za dinamiku i validaciju
korak = 10;
razine = [0:korak:100, 100-korak:-korak:-100, -100+korak:korak:0]';
T_raz = max(0.4, round(0.3*150/numel(razine)/Ts)*Ts);
n_raz = round(T_raz/Ts);
u_step = repelem(razine, n_raz);

T_prbs = max(20, 150 - numel(u_step)*Ts - 2);
u_id = prbs(2/3*T_prbs, Ts, 1);
u_val = prbs(1/3*T_prbs, Ts, 2);
mir = zeros(round(1/Ts), 1);

u = [u_step; mir; u_id; mir; u_val];
n1 = numel(u_step);
n2 = n1 + numel(mir);
n3 = n2 + numel(u_id);
n4 = n3 + numel(mir);
i_step = 1:n1;
i_id = n2+1:n3;
i_val = n4+1:numel(u);

if snimi
    s = stm_spoji('COM3');
    p = stm_pokus(s, u, 'O', [], 'identifikacija');
    clear s
else
    p = load('podaci/identifikacija.mat').mjerenje.podaci;
end

%Izgubljeni uzorci se interpoliraju
k = (0:numel(u)-1)';
y = interp1(round(p.t/Ts), p.brzina, k, 'linear', 'extrap');

%Staticka karakteristika f(u)
y_step = y(i_step);
y_ss = zeros(numel(razine), 1);
for i = 1:numel(razine)
    y_ss(i) = mean(y_step((i-1)*n_raz + round(n_raz/2) + 1 : i*n_raz));
end

f.u = unique(razine);
f.w = zeros(size(f.u));
for i = 1:numel(f.u)
    f.w(i) = mean(y_ss(razine == f.u(i)));
end

%Mrtva zona: w = K (u - u0) za svaki smjer
prag = 10;
poz = f.u > 0 & f.w > prag;
c = polyfit(f.u(poz), f.w(poz), 1);
f.K_poz = c(1);
f.u0_poz = -c(2)/c(1);
neg = f.u < 0 & f.w < -prag;
c = polyfit(f.u(neg), f.w(neg), 1);
f.K_neg = c(1);
f.u0_neg = -c(2)/c(1);
fprintf('Mrtva zona: %.1f %% do %.1f %%\n', f.u0_neg, f.u0_poz);

%Linearni dio G(z): OE i ARX modeli, usporedba na validacijskom skupu
w = interp1(f.u, f.w, min(max(u, -100), 100), 'linear');
data_id = iddata(y(i_id), w(i_id), Ts);
data_val = iddata(y(i_val), w(i_val), Ts);

redovi = [1 1 1; 2 1 1; 1 2 1; 2 2 1];
n_m = size(redovi, 1);
modeli = cell(2*n_m, 1);
tip = strings(2*n_m, 1);
br_par = zeros(2*n_m, 1);
fit = zeros(2*n_m, 1);
opc = compareOptions('InitialCondition', 'z');

for i = 1:n_m
    r = redovi(i, :);
    modeli{2*i-1} = oe(data_id, r);
    modeli{2*i} = arx(data_id, [r(2) r(1) r(3)]);
    tip(2*i-1:2*i) = ["OE"; "ARX"];
    br_par(2*i-1:2*i) = r(1) + r(2);
    [~, fit(2*i-1)] = compare(data_val, modeli{2*i-1}, opc);
    [~, fit(2*i)] = compare(data_val, modeli{2*i}, opc);
    fprintf('[%d %d %d]   OE: %6.2f %%   ARX: %6.2f %%\n', r, fit(2*i-1), fit(2*i));
end

%Parsimonija: najmanje parametara unutar 1 % od najboljeg, kod jednakog broja OE
kand = find(fit >= max(fit) - 1);
[~, j] = min(br_par(kand) + 0.5*(tip(kand) == "ARX"));
best = kand(j);

model.f = f;
model.G = tf(modeli{best});
model.Ts = Ts;
model.fit = fit(best);
[Bz, Az] = tfdata(model.G, 'v');
fprintf('Odabran %s, fit %.2f %%: a = %.4f, b = %.5f, tau = %.1f ms\n', ...
    tip(best), fit(best), -Az(2), Bz(2), -Ts/log(-Az(2))*1000);

save('rezultati/model.mat', 'model');

%Validacija
y_sim = lsim(model.G, w(i_val), (0:numel(i_val)-1)'*Ts);
t_val = (0:numel(i_val)-1)'*Ts;

figure(1)
subplot(2,1,1)
plot(f.u, f.w, 'bo-', 'LineWidth', 1.5)
grid on
xlabel('PWM [%]');
ylabel('Brzina [o/min]');
title('Staticka karakteristika');

subplot(2,1,2)
plot(t_val, y(i_val), 'b', t_val, y_sim, 'r--', 'LineWidth', 1.2)
grid on
xlabel('t [s]');
ylabel('Brzina [o/min]');
legend('Mjerenje', 'Model');
title('Validacija');

function u = prbs(trajanje, Ts, sjeme)
rng(sjeme);
N = round(trajanje/Ts);
u = zeros(N, 1);
predznak = 1;
k = 1;
while k <= N
    zadrzi = randi(round([0.05 0.6]/Ts));
    if rand() < 0.3
        predznak = -predznak;
    end
    kraj = min(k + zadrzi - 1, N);
    u(k:kraj) = predznak*100*rand();
    k = kraj + 1;
end
u = round(u*10)/10;
end
