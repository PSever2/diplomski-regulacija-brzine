function sim = simulacija(model, koc, reg, ref, kut_zad)
% Zatvoreni krug s Hammersteinovim modelom motora i modelom kocnice:
%   w(k+1) = a w(k) + b (f(u) - d),  d suprotan smjeru vrtnje
% reg = [] znaci otvoreni krug (ref je tada PWM [%])

N = numel(ref);
Ts = model.Ts;
[Bz, Az] = tfdata(model.G, 'v');
a = -Az(2);
b = Bz(2);

x = [];
if ~isempty(reg)
    x = zeros(size(reg.A, 1), 1);
end
w = 0;
fi = 0;
kut = 0;
korak_servo = koc.brzina_servo*Ts;

[brzina, u, d_sim, kut_sim] = deal(zeros(N, 1));
for k = 1:N
    if isempty(reg)
        u(k) = ref(k);
    else
        [u(k), ~, x] = regulator_korak(reg, x, ref(k), w);
    end

    %Servo prati zadani kut najvecom brzinom
    kut = kut + max(min(kut_zad(k) - kut, korak_servo), -korak_servo);
    d = interp1(koc.kut, koc.d, kut, 'linear', 'extrap');
    d = max(d, 0)*(1 + interp1(koc.valovanje_kut, koc.valovanje, mod(fi, 360), 'linear', 'extrap'));

    pogon = interp1(model.f.u, model.f.w, min(max(u(k), -100), 100), 'linear');
    if abs(w) > 0.5
        d_ef = d*sign(w);
    else
        d_ef = min(max(pogon, -d), d);  %prianjanje u mirovanju
    end

    brzina(k) = w;
    d_sim(k) = d;
    kut_sim(k) = kut;
    w_nova = a*w + b*(pogon - d_ef);
    if abs(w) > 0.5 && sign(w_nova) ~= sign(w) && abs(pogon) < d
        w_nova = 0;
    end
    fi = fi + w*6*Ts;
    w = w_nova;
end

t = (0:N-1)'*Ts;
sim = table(t, u, brzina, d_sim, kut_sim, 'VariableNames', {'t', 'u', 'brzina', 'd', 'kocnica'});
end
