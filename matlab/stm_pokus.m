function p = stm_pokus(s, profil, nacin, koc, naziv)
% nacin 'O': otvoreni krug, profil je PWM [%]
% nacin 'R': regulacija, profil je referenca brzine [o/min]
% Mjerenje se sprema u podaci/<naziv>.mat

Ts = s.UserData.Ts;
cpr = s.UserData.cpr;
stm_kocnica(s, koc);

%Profil se salje kao segmenti (vrijednost u 0.1, broj uzoraka)
writeline(s, 'C');
v = round(profil(:)*10);
granice = [1; find(diff(v) ~= 0) + 1; numel(v) + 1];
for i = 1:numel(granice) - 1
    trajanje = granice(i+1) - granice(i);
    while trajanje > 0
        dio = min(trajanje, 60000);
        writeline(s, sprintf('D %d %d', v(granice(i)), dio));
        trajanje = trajanje - dio;
    end
end
flush(s, 'input');
writeline(s, 'N');
red = "";
while ~startsWith(red, 'N,')
    red = strtrim(readline(s));
end

%Pokretanje i prijem uzoraka
N = numel(profil);
X = zeros(N, 8);
n = 0;
flush(s, 'input');
writeline(s, nacin);
t_h = tic;
gotovo = false;
try
    while ~gotovo
        if toc(t_h) > 0.2
            writeline(s, 'H');
            t_h = tic;
        end
        red = strtrim(readline(s));
        if startsWith(red, 'KRAJ')
            gotovo = true;
        elseif startsWith(red, 'WATCHDOG')
            error('STM je zaustavio motor (watchdog).');
        else
            x = sscanf(red, '%d,%d,%d,%d,%d,%d,%d,%d');
            if numel(x) == 8
                n = n + 1;
                X(n, :) = x';
            end
        end
    end
catch greska
    writeline(s, 'S');
    rethrow(greska);
end
X = X(1:n, :);

t = X(:,1)*Ts;
ref = nan(n, 1);
if nacin == 'R'
    ref = X(:,2)/10;
end
u = X(:,3)/10;
poz = X(:,4);
brzina = X(:,5)/10;
u_is_r = X(:,6)/16*3300/4095;
u_is_l = X(:,7)/16*3300/4095;
kocnica = X(:,8)/10;

p = table(t, ref, u, brzina, poz, u_is_r, u_is_l, kocnica);
p.Properties.UserData = struct('Ts', Ts, 'cpr', cpr);

mjerenje = struct('podaci', p, 'profil', profil(:), 'nacin', nacin, 'kocenje', koc, 'naziv', naziv);
save(fullfile('podaci', naziv + ".mat"), 'mjerenje');
fprintf('%s: %d uzoraka\n', naziv, n);
pause(0.5);
end
