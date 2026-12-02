function s = stm_spoji(port)

s = serialport(port, 460800, 'Timeout', 2);
configureTerminator(s, 'LF');
pause(0.2);
flush(s);

writeline(s, 'S');
writeline(s, 'I');

info = [];
t0 = tic;
while toc(t0) < 2
    red = strtrim(readline(s));
    if startsWith(red, 'INFO')
        v = str2double(split(red, ','));
        info.Ts = v(2)/1e6;
        info.cpr = v(3);
        info.verzija = v(4);
        break
    end
end

if isempty(info)
    error('STM ne odgovara na portu %s.', port);
end
s.UserData = info;
fprintf('Spojeno na %s: Ts = %.3f s, cpr = %d\n', port, info.Ts, info.cpr);
end
