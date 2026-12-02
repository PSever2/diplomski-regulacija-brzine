function stm_kocnica(s, koc)
% koc.tip: 0 bez, 1 konstantno, 2 skok, 3 impuls, 4 pravokutni, 5 sinus, 6 rampa
% koc.a, koc.b [stupnjevi], koc.t0, koc.T [s]

if isempty(koc)
    koc = struct('tip', 0, 'a', 0, 'b', 0, 't0', 0, 'T', 1);
end
naredba = sprintf('B %d %.1f %.1f %d %d', koc.tip, koc.a, koc.b, round(koc.t0*1000), round(koc.T*1000));

for pokusaj = 1:3
    flush(s, 'input');
    write(s, uint8(10), 'uint8');
    writeline(s, naredba);
    t = tic;
    while toc(t) < 0.5
        red = strtrim(string(readline(s)));
        if startsWith(red, 'OK,B')
            return
        elseif startsWith(red, 'ERR,B')
            error('STM je odbio profil kocenja.');
        end
    end
end
error('STM nije potvrdio profil kocenja.');
end
