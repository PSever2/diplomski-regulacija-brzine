function kut = kut_kocnice(koc, N, Ts)
% Zadani kut kocnice po uzorcima, isti racun kao kocnica.c

kut = zeros(N, 1);
if isempty(koc) || koc.tip == 0
    return
end
t0 = round(koc.t0/Ts);
T = max(round(koc.T/Ts), 1);
t = (0:N-1)' - t0;
po = t >= 0;
kut(:) = koc.a;

switch koc.tip
    case 1  %konstantno
        kut(:) = koc.b;
    case 2  %skok
        kut(po) = koc.b;
    case 3  %impuls
        kut(po & t < T) = koc.b;
    case 4  %pravokutni
        kut(po & mod(t, T) < floor(T/2)) = koc.b;
    case 5  %sinus
        kut(po) = koc.a + (koc.b - koc.a)*0.5*(1 - cos(2*pi*mod(t(po), T)/T));
    case 6  %rampa
        kut(po) = koc.a + (koc.b - koc.a)*min(t(po)/T, 1);
end
end
