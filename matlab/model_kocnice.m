clc;
clear;
close all;

Ts = 0.002;
cpr = 4000;
snimi = false;

kutovi = [0 20 40 50 60 70 80 90 120 150 180];
pwm = [60 -60 30];

%Stalni PWM uz kocnicu na zadanom kutu, 3 s po pokusu
if snimi
    s = stm_spoji('COM3');
    for j = 1:numel(pwm)
        for kut = kutovi
            koc = struct('tip', 1, 'a', 0, 'b', kut, 't0', 0, 'T', 1);
            stm_pokus(s, pwm(j)*ones(round(3/Ts), 1), 'O', koc, sprintf('otv_kocnica_p%d_k%d', pwm(j), kut));
        end
    end
    stm_kocnica(s, []);
    clear s
end

%Poremecaj d(kut) = pad stacionarne brzine u odnosu na voznju bez kocnice [o/min]
d = nan(numel(kutovi), numel(pwm));
for j = 1:numel(pwm)
    w0 = srednja_brzina(pwm(j), 0, Ts);
    for i = 1:numel(kutovi)
        w = srednja_brzina(pwm(j), kutovi(i), Ts);
        if abs(w) > 15
            d(i,j) = (w0 - w)*sign(w0);
        end
    end
end
koc.kut = kutovi(:);
koc.d = mean(d, 2, 'omitnan');
koc.d(kutovi <= 40) = 0;

%Pretvorba u moment na izlaznoj osovini: T = kT d
i_red = 14;
eta = 0.08/(14*0.0078);
Ke = 60/(2*pi)/(5.07/0.12*i_red);
R = Ke^2*(2*pi/60)*(6500 - 5290)/0.0078;
koc.kT = i_red^2*eta*Ke^2/R*2*pi/60;
koc.T = koc.kT*koc.d;
koc.brzina_servo = 600;  %stupnjeva/s

%Valovanje momenta po kutu izlazne osovine (sinkroni prosjek)
rub = (0:5:360)';
eps_k = zeros(numel(rub)-1, 2);
kk = [90 180];
for j = 1:2
    q = load(sprintf('podaci/otv_kocnica_p60_k%d.mat', kk(j))).mjerenje.podaci;
    idx = round(0.5/Ts):height(q);
    v = q.brzina(idx);
    fi = mod(q.poz(idx), cpr)/cpr*360;
    [~, ~, bin] = histcounts(fi, rub);
    sr = accumarray(bin, v - mean(v), [numel(rub)-1 1], @mean, 0);
    eps_k(:,j) = -sr/koc.d(koc.kut == kk(j));
end
koc.valovanje_kut = rub(1:end-1) + 2.5;
koc.valovanje = mean(eps_k, 2);

disp(table(koc.kut, koc.d, koc.T*1000, 'VariableNames', {'kut', 'd_rpm', 'T_mNm'}));
fprintf('kT = %.4g Nm/(o/min)\n', koc.kT);
save('rezultati/kocnica.mat', 'koc');

figure(1)
plot(koc.kut, koc.T*1000, 'bo-', 'LineWidth', 1.5)
grid on
xlabel('Kut kocnice [\circ]');
ylabel('T [mNm]');
title('Moment kocenja');

function w = srednja_brzina(pwm, kut, Ts)
q = load(sprintf('podaci/otv_kocnica_p%d_k%d.mat', pwm, kut)).mjerenje.podaci;
w = mean(q.brzina(round(1.5/Ts):end));
end
