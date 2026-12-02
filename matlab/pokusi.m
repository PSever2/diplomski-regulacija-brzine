clc;
clear;
close all;

Ts = 0.002;
snimi = false;  %true = pokusi na postavu

load('rezultati/model.mat');
load('rezultati/kocnica.mat');
load('rezultati/regulatori.mat');
oznake = ["p", "pi", "lqr", "lqg"];

%Pokusi: referenca [o/min] i profil kocenja (tip, a, b, t0, T)
skokovi = repelem([0 150 300 100 -200 0]', round(1.5/Ts));
stalna = @(r, t) r*ones(round(t/Ts), 1);
kp = @(tip, a, b, t0, T) struct('tip', tip, 'a', a, 'b', b, 't0', t0, 'T', T);

pk = struct('ime', {}, 'ref', {}, 'koc', {});
pk(1) = struct('ime', 'skokovi', 'ref', skokovi, 'koc', []);
pk(2) = struct('ime', 'kocnica_skok', 'ref', stalna(200, 6), 'koc', kp(3, 0, 90, 1.5, 3));
pk(3) = struct('ime', 'kocnica_sinus', 'ref', stalna(200, 7), 'koc', kp(5, 0, 90, 1, 2));
pk(4) = struct('ime', 'kocnica_pravokutni', 'ref', stalna(200, 6), 'koc', kp(4, 0, 80, 1, 1));
pk(5) = struct('ime', 'kocnica_jaka', 'ref', stalna(150, 6), 'koc', kp(3, 0, 150, 1.5, 3));
pk(6) = struct('ime', 'skokovi_teret', 'ref', skokovi, 'koc', kp(1, 0, 70, 0, 1));
pk(7) = struct('ime', 'kocnica_natrag', 'ref', stalna(-200, 6), 'koc', kp(3, 0, 90, 1.5, 3));

if snimi
    s = stm_spoji('COM3');
    for i = 1:4
        stm_regulator(s, reg{i});
        for j = 1:numel(pk)
            stm_pokus(s, pk(j).ref, 'R', pk(j).koc, "zk_" + oznake(i) + "_" + pk(j).ime);
        end
    end
    stm_kocnica(s, []);
    clear s
end

%Usporedba mjerenja i simulacije
g = round(0.016/Ts);  %pomicni prosjek 16 ms
IAE = zeros(4, numel(pk));
IAE_sim = zeros(4, numel(pk));
propad = nan(4, numel(pk));

for j = 1:numel(pk)
    kut = kut_kocnice(pk(j).koc, numel(pk(j).ref), Ts);
    figure(j)
    for i = 1:4
        m = load("podaci/zk_" + oznake(i) + "_" + pk(j).ime + ".mat").mjerenje.podaci;
        s = simulacija(model, koc, reg{i}, pk(j).ref, kut);
        n = min(height(m), height(s));
        m = m(1:n, :);
        s = s(1:n, :);
        y = movmean(m.brzina, g);

        e = m.ref - y;
        e_sim = m.ref - s.brzina;
        IAE(i,j) = sum(abs(e))*Ts;
        IAE_sim(i,j) = sum(abs(e_sim))*Ts;
        koci = m.kocnica > 0;
        if any(koci)
            propad(i,j) = max(e(koci).*sign(m.ref(koci) + eps));
        end

        subplot(4,1,i)
        plot(m.t, y, 'b', s.t, s.brzina, 'r--', m.t, m.ref, 'k:', 'LineWidth', 1.2)
        grid on
        ylabel('n [o/min]');
        title(reg{i}.naziv);
    end
    xlabel('t [s]');
    legend('Mjerenje', 'Simulacija', 'Referenca');
end

for j = 1:numel(pk)
    fprintf('\n%s\n', pk(j).ime);
    for i = 1:4
        fprintf('  %-16s IAE = %6.1f (%5.1f)   propad = %5.1f\n', reg{i}.naziv, IAE(i,j), IAE_sim(i,j), propad(i,j));
    end
end
