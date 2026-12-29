// Los aparatos, medidos en pixeles de su imagen (y hacia abajo, z hacia quien mira). La app apoya encima la rueda, la luz, la pantalla y el color de las teclas.
const NEGRO = "Ma(vec3(.022), .42, 0., vec3(0))";
const micro = (W, H, C, rueda, luz, cuerpo, metal, reja) => ({t: [W, H], z: 42, g: `
const float C = ${C.toFixed(2)}, YR = ${rueda.toFixed(2)}, YL = ${luz.toFixed(2)};
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(C, 0, 0); float ax = abs(q.x);
    float y = q.y, rad = mix(42., 39., smoothstep(100., 268., y)), b = ex(length(q.xz) - rad, y - 183., 86., 9.);
    b = max(b, -(abs(length(vec2(q.x, y - YR)) - 13.4) - .9) + step(q.z, 0.) * 99.);
    O(b, 1) O(cap(q, vec3(0, 67, 0), vec3(0, 97, 0), 40.), 2) O(cy(q - vec3(0, 98, 0), 43.2, 4., 1.6), 3) O(cy(q - vec3(0, 60, 0), 40.6, 1.1, .5), 3)
    O(cz(q - vec3(0, YR, 40), 10.6 + .25 * sin(atan(q.x, y - YR) * 34.), 9., 2.2), 3) O(cz(q - vec3(0, YL, 40), 5.4, 4.4, 1.2), 4)
    O(cx(vec3(ax, y, q.z) - vec3(60, 205, 0), 13.6 + .45 * sin(atan(y - 205., q.z) * 30.), 7.5, 2.), 5) O(cx(vec3(ax, y, q.z) - vec3(48, 205, 0), 8., 8., 1.), 3)
    float u = ex(max(max(ax - 60., 50.5 - ax - max(y - 266., 0.) * 6.), max(186. - y, y - 297. + max(ax - 48., 0.) * max(ax - 48., 0.) * .10)) * .6, q.z, 13., 3.);
    float w = mix(24., 41., smoothstep(296., 332., y)) + 2. * smoothstep(370., 392., y), pierna = max(ax - w, max(288. - y, y - 396.)), arco = y < 349. ? length(vec2(ax, y - 349.)) - 24. : ax - 24.;
    float pi_ = ex(max(pierna * .8, -arco), q.z, 14., 4.); O(un(u, pi_, 9.), 5) O(cy(q - vec3(0, 279, 0), 13., 13., 2.), 3)
    O(un(cy(q - vec3(0, 409, 0), 76., 12., 6.), cy(q - vec3(0, 396, 0), 66., 5., 3.), 6.), 5) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { vec3 q = p - vec3(C, 0, 0);
    if (i == 1) { n = normalize(n + (ha(floor(p * 3.)) - .5) * .035); return ${cuerpo}; }
    if (i == 2) { float lat = q.y < 67. ? 67. - 40. * asin(clamp((67. - q.y) / 40., 0., 1.)) : q.y, f = lat / 2.7, an = atan(q.x, q.z) * 40. / 2.9 + .5 * mod(floor(f), 2.); vec2 k = vec2(fract(an) - .5, fract(f) - .5); float ag = smoothstep(.42, .30, length(k)); n = normalize(n + vec3(k.x, k.y, 0) * .9 * (1. - ag)); return Ma(mix(${reja}, vec3(.004), ag), .34, 1. - ag, vec3(0)); }
    if (i == 4) return Ma(vec3(.03), .25, 0., vec3(0)); if (i == 3) return ${metal}; return ${metal.replace(/, \.\d+, 1\./, ", .40, 1.")}; }`});

const HUE = "fract(.79 - .87 * clamp(X, 0., 1.))";
const FILAS = [[0, [[0, 1, "Esc"], [2, 1, "F1"], [3, 1, "F2"], [4, 1, "F3"], [5, 1, "F4"], [6.5, 1, "F5"], [7.5, 1, "F6"], [8.5, 1, "F7"], [9.5, 1, "F8"], [11, 1, "F9"], [12, 1, "F10"], [13, 1, "F11"], [14, 1, "F12"], [15.25, 1, "PrtSc"], [16.25, 1, "ScrLk"], [17.25, 1, "Pause"], [18.5, 1, "A1"], [19.5, 1, "A2"], [20.5, 1, "A3"], [21.5, 1, "Mode"]]],
    [1.25, [..."`1234567890-="].map((t, k) => [k, 1, t]).concat([[13, 2, "Backspace"], [15.25, 1, "Ins"], [16.25, 1, "Home"], [17.25, 1, "PgUp"], [18.5, 1, "Num"], [19.5, 1, "/"], [20.5, 1, "*"], [21.5, 1, "-"]])],
    [2.25, [[0, 1.5, "Tab"]].concat([..."QWERTYUIOP[]"].map((t, k) => [1.5 + k, 1, t]), [[13.5, 1.5, "\\"], [15.25, 1, "Del"], [16.25, 1, "End"], [17.25, 1, "PgDn"], [18.5, 1, "7"], [19.5, 1, "8"], [20.5, 1, "9"], [21.5, 1, "+", 2]])],
    [3.25, [[0, 1.75, "Caps"]].concat([..."ASDFGHJKL;'"].map((t, k) => [1.75 + k, 1, t]), [[12.75, 2.25, "Enter"], [18.5, 1, "4"], [19.5, 1, "5"], [20.5, 1, "6"]])],
    [4.25, [[0, 2.25, "Shift"]].concat([..."ZXCVBNM,./"].map((t, k) => [2.25 + k, 1, t]), [[12.25, 2.75, "Shift"], [16.25, 1, "↑"], [18.5, 1, "1"], [19.5, 1, "2"], [20.5, 1, "3"], [21.5, 1, "Enter", 2]])],
    [5.25, [[0, 1.25, "Ctrl"], [1.25, 1.25, "◆"], [2.5, 1.25, "Alt"], [3.75, 6.25, ""], [10, 1.25, "Alt"], [11.25, 1.25, "◆"], [12.5, 1.25, "Menu"], [13.75, 1.25, "Ctrl"], [15.25, 1, "←"], [16.25, 1, "↓"], [17.25, 1, "→"], [18.5, 2, "0"], [20.5, 1, "."]]]];
const M75 = [[0, [..."EFFFFFFFFFFFF"].map((t, k) => [k, 1, k ? "F" + k : "Esc"]).concat([[13, 1, "Del"], [14.25, 1, "◆"]])]].concat(FILAS.slice(1).map(([y, f], n) => [y, f.filter(k => k[0] < (n == 3 ? 12 : n == 4 ? 10 : 15)).concat([[[14.25 + 1, 1, "Home"]], [[15.25, 1, "PgUp"]], [[15.25, 1, "PgDn"]], [[12.25, 1.75, "Shift"], [14.25, 1, "↑"], [15.25, 1, "End"]], [[10, 1, "Alt"], [11, 1, "Fn"], [12, 1, "Ctrl"], [13.25, 1, "←"], [14.25, 1, "↓"], [15.25, 1, "→"]]][n])]));
const elige = o => (o.comp ? M75 : FILAS).slice(o.desde || 0).map(([y, f]) => [y - (o.desde ? 1.25 : 0), f.filter(k => k[0] + k[1] <= (o.hasta || 99) + .01)]);
export function teclas(M) {
    const FILAS = elige(M.op), datos = new Float32Array(90 * 25 * 4), {x0, y0, u, v} = M.teclado;
    for (const [y, f] of FILAS) for (const [x, a, , b = 1] of f) for (let j = 0; j < b * 4; j++) for (let i = 0; i < a * 4; i++) datos.set([x, y, a, b], ((y * 4 + j) * 90 + x * 4 + i) * 4);
    return {datos, dibuja(g, Z) { g.fillStyle = "#fff"; g.textAlign = "center"; g.textBaseline = "middle"; for (const [y, f] of FILAS) for (const [x, a, t, b = 1] of f) { g.font = `600 ${u * Z * (t.length == 1 ? .34 : .20)}px F, sans-serif`; g.fillText(t, (x0 + (x + a / 2) * u) * Z, (y0 + (y + b / 2 - .03) * v) * Z); } }};
}
const teclado = (W, H, m, arriba, alto, op = {}) => { const kw = W - 2 * m, kh = H - 2 * m, ANC = op.comp ? 16.25 : op.hasta || 22.5, AL = op.desde ? 5 : 6.25, u = kw * .964 / ANC, x0 = m + kw * .018, y0 = m + kh * arriba, v = kh * alto / AL; return {op, t: [W, H], u, z: u * .5, alto: u * .9, max: u * 26, lejos: W * 5, paso: .8, teclado: {x0, y0, u, v}, g: `
const vec2 O0 = vec2(${x0.toFixed(3)}, ${y0.toFixed(3)}), UV = vec2(${u.toFixed(4)}, ${v.toFixed(4)}), CA = vec2(${kw.toFixed(2)}, ${kh.toFixed(2)}); const float MG = ${m.toFixed(2)};
vec4 celda(ivec2 i) { if (i.x < 0 || i.y < 0 || i.x > 89 || i.y > 24) return vec4(0); return texelFetch(tec, i, 0); }
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec2 c = p.xy - MG - CA * .5; float base = ex(r2(c, CA * .5, U * .22), p.z + U * .45, U * .50, U * .06); O(base, 1)
    ${op.resto === 0 || op.comp ? "" : op.reposo ? "{ vec3 w = p - vec3(MG + CA.x * .5, MG + CA.y * .82, -U * .25); O(rb(w, vec3(CA.x * .496, CA.y * .172, U * .62), U * .5), 2) O(rb(p - vec3(MG + CA.x * .5, MG + CA.y * .622, -U * .4), vec3(CA.x * .499, CA.y * .022, U * .42), U * .08), 2) }" : "O(ex(r2(p.xy - vec2(MG + CA.x * .5, MG + CA.y * .945), vec2(CA.x * .5, CA.y * .055), U * .12), p.z + U * .3, U * .52, U * .12), 2)"}
    if (p.z > U * .75) { O(p.z - U * .62, 3) return r; }
    vec2 g = (p.xy - O0) / UV * 4.; ivec2 i = ivec2(floor(g)); vec4 k = celda(i);
    if (k.z > 0.) { vec2 h = k.zw * UV * .5, q = p.xy - O0 - (k.xy + k.zw * .5) * UV, aq = abs(q); float bord = min(h.x - aq.x, h.y - aq.y); q.y += U * .035 * clamp(p.z / (U * .5), 0., 1.);
        float s = clamp((p.z - U * .06) / (U * .44), 0., 1.), e = U * (.045 + .035 * s * s + .055 * s), hun = U * .035 * (1. - min(1., pow(abs(q.x) / (h.x - U * .1), 2.))); float d = max(r2(q, h - e, U * .13) * .93, abs(p.z - U * .28) - U * .22 + hun); float t = ex(r2(q, h - e, U * .13) * .93, p.z - U * ${op.baja ? ".12" : ".28"} + hun * .5, U * ${op.baja ? ".12" : ".22"} - hun * .5, U * .035); O(min(t, max(bord, 0.) + U * .05), 3) }
    else { vec2 f = fract(g); vec2 a = min(f, 1. - f) * UV * .25; O(min(a.x, a.y) + U * .05, 3) }
    return r; }
Ma mate(int i, vec3 p, inout vec3 n) { float X = (p.x - O0.x) / (UV.x * ${ANC.toFixed(2)}); vec3 col = mt(${HUE}, .0); col = mix(col, vec3(dot(col, vec3(.3, .55, .15))), .06);
    if (i == 2) { n = normalize(n + (vec3(ha(floor(p * 4.)), ha(floor(p.yzx * 4.)), .5) - .5) * .05); return Ma(vec3(.008), ${op.reposo ? ".55" : ".42"}, 0., vec3(0)); }
    if (i == 1) { vec3 e = vec3(0); if (p.z > -U * .1) { vec2 g = (p.xy - O0) / UV; float mn = 9.; ivec2 b = ivec2(floor(g * 4.)); for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { vec4 k = celda(b + ivec2(x, y)); if (k.z > 0.) { vec2 q = abs(g - k.xy - k.zw * .5) - k.zw * .5 + .10; mn = min(mn, length(max(q, 0.))); } } e = col * ${op.luz === 0 ? "0." : op.blanco ? "5." : "11."} * exp(-mn * mn * 90.); } return Ma(vec3(${op.blanco ? ".50" : op.gris ? ".045" : ".012"}), .45, 0., e); }
    vec3 e = vec3(0); vec3 ba = vec3(${op.blanco ? ".62" : ".009"}); ${op.gris ? "{ vec2 g = (p.xy - O0) / UV; vec4 k = celda(ivec2(floor(g * 4.))); bool mod_ = k.z > 1.1 && k.z < 5. || k.x > 13.9 || k.y < .5; ba = mod_ ? vec3(.030, .034, .042) : vec3(.115, .12, .13); if (k.x < .5 && k.y < .5) ba = vec3(.50, .07, .02); }" : ""} if (n.z > .7 && p.z > U * ${op.baja ? ".12" : ".36"}) { float l = texture(let_, p.xy / R).a; e = ${op.luz === 0 ? "vec3(1.1)" : op.blanco ? "col * .9" : "mix(col, vec3(1), .42) * 2.9"} * l; ba *= 1. - l; } n = normalize(n + (vec3(ha(floor(p * 5.)), ha(floor(p.yzx * 5.)), .5) - .5) * .04); return Ma(ba, .40, 0., e); }`}; };

const raton = o => { const a = {ancho: 98, cintura: 8, frente: 7.5, largo: 199, alto: 62, asim: 0, color: "vec3(.0085)", rueda: "vec3(.010)", luz: 8, ...o}, cab = a.cable ? 1 : 0, L = cab ? 172 : a.largo, C = cab ? 253 : 226, y0 = C - L; return {t: [a.juego || a.ergo ? 300 : 254, 452], z: 40, paso: .5, g: `
const float X0 = ${a.juego || a.ergo ? "168." : "127."}, YC = ${C}., LA = ${L}., Y0 = ${y0}.;
float eje(float y) { return X0 + ${a.asim.toFixed(1)} * sin((y - YC) / 75.); }
float ancho(float y) { float t = (y - YC) / LA; return ${a.ancho.toFixed(1)} * (1. - .085 * smoothstep(-.35, -1., t)) - ${a.cintura.toFixed(1)} * exp(-pow((t - .12) / .30, 2.)); }
float cuerpo(vec3 p, float m) { float y = p.y - YC, w = ancho(p.y) - m, l = LA - m, h = mix(${(a.alto * .66).toFixed(1)}, ${a.alto.toFixed(1)}, smoothstep(-LA, LA * .2, y)) * (1. - .18 * smoothstep(LA * .2, LA, y)) - m, e = y < 0. ? ${a.frente.toFixed(1)} : 2.55; float x = (p.x - eje(p.y)); y += y < 0. ? 10. * x * x / (w * w) * smoothstep(0., -LA, y) * -1. : 0.;
    float s = pow(abs(x) / w, 2.8) + pow(abs(y) / l, e) + pow(abs(p.z) / h, p.z > 0. ? 2.3 : 6.); return (pow(s, 1. / 2.8) - 1.) * 58.; }
float hex(vec2 p, float s) { p /= s; vec2 a = mod(p, vec2(1, 1.732)) - vec2(.5, .866), b = mod(p - vec2(.5, .866), vec2(1, 1.732)) - vec2(.5, .866), g = dot(a, a) < dot(b, b) ? a : b; g = abs(g); return (max(dot(g, vec2(.5, .866)), g.x) - .5) * s; }
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); float x = p.x - eje(p.y), ax = abs(x), w = ancho(p.y), c = cuerpo(p, 0.); c = max(c, -p.z - 8.); float yj = Y0 + LA * ${a.oficina ? ".78" : ".90"};
    float junta = p.y - yj + ${a.juego ? "abs(x) * .45" : "9. * x * x / (w * w)"}, ra = 1e3;
    if (p.z > 0.) { ra = max(ax - 1.2, p.y - yj); ra = min(ra, max(abs(junta) - 1.1, ax - w + 10.)); ra = min(ra, max(abs(ax - w + 11.) - 1., p.y - yj)); ${a.juego ? "ra = min(ra, max(abs(ax - 24. - (p.y - Y0) * .05) - 1., p.y - yj - 40.)); ra = min(ra, max(abs(ax - 60. + (p.y - yj) * .35) - 1., yj - p.y));" : ""}${a.oficina ? "ra = min(ra, abs(cuerpo(vec3(p.xy, 30.), 16.)) - 1.1);" : ""} }
    float dentro = cuerpo(p, 4.5); c = max(c, -max(ra, -dentro));
    ${a.panal ? "float zo = max(p.y < YC ? 1e3 : cuerpo(vec3(p.xy, 20.), 17.), YC + 14. - p.y); float zi = max(max(p.y - yj + 14., Y0 + 50. - p.y), abs(ax - 58.) - 20.); zo = min(zo, zi); float hu = max(hex(p.xy, 21.) + 2.6, zo); c = max(c, -max(hu, 6. - p.z)); O(max(cuerpo(p, 26.), YC - 20. - p.y), 13) O(max(cuerpo(p, 26.), p.y - YC + 20.), 1)" : ""}
    float yr = Y0 + ${a.oficina ? "66." : "82."}, zr = ${(a.alto * .36).toFixed(1)}; c = qu(c, ex(r2(vec2(x, p.y - yr), vec2(14.5, 39), 14.), p.z - 60., 46., 1.), 4.);
    ${a.ergo ? `vec3 k = p - vec3(X0 - 74., 268., 2.); k.xy = gi(k.xy, .25); float ala = el(k, vec3(62., 104., 40.)); ala = max(ala, -p.z - 8.); float ond = .8 * smoothstep(0., .9, cos((k.y + k.x * .7) * .62)) * smoothstep(-6., -20., x + 70.); c = un(c, (ala + ond) * .9, 26.);` : ""}
    ${a.juego ? `vec3 k = p - vec3(X0 - 66., 286., 0.); k.xy = gi(k.xy, .22); float ala = max(el(k, vec3(60., 92., 30.)), -p.z - 8.); c = un(c, ala, 10.);` : ""}
    O(c, 1)
    vec3 q = vec3(x, p.y - yr, p.z - zr); float an = atan(q.y, q.z), R = ${(a.alto * .52).toFixed(1)}; O(cx(q, R - .8 * smoothstep(.15, .5, abs(fract(an * 6.4) - .5)), 8.6, 3.2), 21) O(cx(q, R - .9, 10.4, 1.2), ${a.ergo ? 3 : 6}) ${a.ergo ? "O(cx(q, R + .3, 9.6, 1.4), 3)" : ""}
    ${a.juego ? "for (int i = 0; i < 2; i++) O(rb(p - vec3(X0, Y0 + 142. + float(i) * 25., zr + R * .86), vec3(6., 9.5, 5.), 3.), 6)" : a.ergo ? "O(rb(p - vec3(X0, Y0 + 146., zr + R * .92), vec3(7., 9., 4.), 3.), 6)" : "O(cz(p - vec3(X0, Y0 + 205., " + (a.alto * .995).toFixed(1) + "), 2., 3.4, .8), " + a.luz + ")"}
    float bx = eje(p.y) - w * ${a.ergo ? "1.02" : ".955"}, zb = ${a.ergo || a.juego ? "30." : "20."}; vec3 s1 = vec3(p.x - bx, p.y - Y0 - 146., p.z - zb), s2 = vec3(p.x - bx, p.y - Y0 - 204., p.z - zb); s1.xz = gi(s1.xz, .45); s2.xz = gi(s2.xz, .45);
    float bt = min(rb(s1, vec3(4.2, 27, 7.5), 4.), rb(s2, vec3(4.2, 26, 7.5), 4.)); O(bt, ${a.color.includes(".74") ? 16 : a.ergo ? 6 : 22})
    ${a.juego ? "vec3 s3 = vec3(p.x - bx + 14., p.y - Y0 - 200., p.z - 26.); O(rb(s3, vec3(5., 30., 6.), 4.), 6) O(max(abs(cuerpo(vec3(p.xy, 4.), -1.)) - 2., max(abs(p.z - 2.) - 2.5, YC + 40. - p.y)), 13)" : ""}
    ${cab ? "O(bz(p, vec3(X0, Y0 + 6., 12), vec3(X0, 50, 14), vec3(X0 + 9., 24, 8), 4.6), 2) O(cy(p - vec3(X0, Y0 - 1., 12), 7.2, 11., 2.), 2)" : ""}
    return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 21) return Ma(${a.rueda}, .5, 0., vec3(0)); if (i == 22) { n = gr(n, p, .02); return Ma(vec3(.007), .24, 0., vec3(0)); } if (i == 1) { n = gr(n, p, .035); ${a.oficina ? "if (cuerpo(vec3(p.xy, 30.), 16.) > 0.) return Ma(vec3(.10, .105, .115), .42, 0., vec3(0));" : ""} ${a.juego ? "if (abs(p.x - X0) > 60. - (p.y - Y0 - LA * .9) * .35 && p.y > Y0 + LA * .9) return Ma(vec3(.012), .62, 0., vec3(0));" : ""} return Ma(${a.color}, .37, 0., vec3(0)); } return tipo(i, p, n, vec3(0)); }`}; };

const frente = mic => ({t: [420, 452], z: 40, paso: .75, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); float ax = abs(p.x - 210.); vec2 g = vec2(ax, p.y - 212.); float a = length(g / vec2(143, 178)), d = a * (a - 1.) / max(length(g / vec2(143. * 143., 178. * 178.)), 1e-4); if (a < .5) d = -60.; O(ex(max(abs(d) - 5., p.y - 240.), p.z + 10., 21., 4.5), 1) float sep = 17. * smoothstep(222., 120., p.y); O(ex(max(abs(d + sep) - 4.5, p.y - 214.), p.z + 10., 25., 4.), 10)
    vec3 c = vec3(ax, p.yz) - vec3(132, 312, -4); c.xy = gi(c.xy, -.10); c.xz = gi(c.xz, .62); vec2 o = vec2(c.x, c.y); float cu = ex(r2(o, vec2(72, 98), 70.), c.z + 20., 24., 18.); O(cu, 1) O(ex(abs(r2(o, vec2(72.6, 98.6), 70.)) - 1.2, c.z + 14., 3., .8), 6)
    float al = r2(o, vec2(46, 70), 45.); float t = length(vec2(al, c.z - 14.)) - 23.; O(max(t, -c.z - 4.), 2) O(max(al, abs(c.z - 5.) - 2.), 10) O(rb(vec3(ax, p.yz) - vec3(146, 220, -10), vec3(6, 34, 12), 4.), 3) ${mic ? "float bo = bz(p, vec3(52, 392, -14), vec3(70, 420, 24), vec3(128, 415, 52), 4.); O(bo, 2) O(cap(p, vec3(128, 414, 52), vec3(150, 409, 54), 9.5), 10)" : ""} return r; }`});

export const MODELOS = {
yeti0: micro(205, 451, 102, 205.1, 170.3, "Ma(vec3(.010, .0115, .012), .33, 0., vec3(0))", "Ma(vec3(.075, .072, .069), .28, 1., vec3(0))", "vec3(.045)"),
yeti1: micro(208, 450, 102.3, 200.3, 164.8, "Ma(vec3(.80, .81, .82), .36, 1., vec3(0))", "Ma(vec3(.86, .86, .87), .22, 1., vec3(0))", "vec3(.80, .78, .74)"),
yeti2: micro(205, 451, 102.8, 203.2, 168.9, "Ma(vec3(.045, .15, .29), .30, 0., vec3(0))", "Ma(vec3(.62, .63, .65), .24, 1., vec3(0))", "vec3(.70, .70, .71)"),
micro: {t: [205, 451], z: 40, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(102, 0, 0); O(cap(q, vec3(0, 72, 0), vec3(0, 118, 0), 45.), 2) O(cy(q - vec3(0, 124, 0), 46.6, 3.4, 1.4), 3) O(max(cap(q, vec3(0, 128, 0), vec3(0, 228, 0), 45.), 125. - q.y), 1)
    O(cz(q - vec3(0, 205, 41), 11., 8., 2.4), 3) O(cz(q - vec3(0, 168, 42), 5., 4.6, 1.4), 3) O(cy(q - vec3(0, 330, 0), 6.5, 66., 1.), 3) O(cy(q - vec3(0, 279, 0), 11., 9., 3.), 1) O(un(cy(q - vec3(0, 411, 0), 66., 10., 7.), cy(q - vec3(0, 397, 0), 14., 9., 4.), 12.), 1) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { vec3 q = p - vec3(102, 0, 0); if (i == 2) { float f = q.y / 6.; float k = fract(f) - .5; float ag = smoothstep(.34, .22, abs(k)); n = normalize(n + vec3(0, k, 0) * 1.4 * (1. - ag)); return Ma(mix(vec3(.15), vec3(.004), ag), .32, 1. - ag, vec3(0)); } if (i == 3) return Ma(vec3(.45), .25, 1., vec3(0)); n = normalize(n + (ha(floor(p * 3.)) - .5) * .03); return Ma(vec3(.018), .4, 0., vec3(0)); }`},

rog: {t: [338, 452], z: 24, paso: .8, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); float ax = abs(p.x - 169.); vec3 pr = p; { float k = 1. + .17 * smoothstep(215., 27., p.y) * smoothstep(-20., 215., p.y) + .08 * smoothstep(330., 425., p.y); p.x = 169. + (p.x - 169.) * k; }
    float tapa = ex(r2(p.xy - vec2(169, 129), vec2(141, 102), 54.), p.z, 30., 15.); tapa = qu(tapa, ex(r2(p.xy - vec2(169, 131), vec2(128, 88), 44.), p.z - 34., 32., 10.), 4.); O(tapa, 1)
    float fondo = p.z - 4. + 16. * smoothstep(9., -9., un(r2(vec2(ax - 54. + (p.y - 110.) * .10, p.y - 104.), vec2(21, 48), 14.), length((vec2(ax - 62., p.y - 158.)) * vec2(.8, 1.)) - 32., 12.)) - 11. * exp(-pow((ax - 0.) / 17., 2.)) * smoothstep(40., 70., p.y); O(max(fondo * .7, r2(p.xy - vec2(169, 131), vec2(130, 90), 44.)), 2)
    float ba = ex(r2(p.xy - vec2(169, 325), vec2(143, 100), 60.), p.z, 42., 20.); ba = qu(ba, ex(r2(p.xy - vec2(169, 308), vec2(124, 70), 42.), p.z - 40., 24., 9.), 5.); O(ba, 1)
    float huec = p.z - 18. - 5. * smoothstep(8., 0., abs(r2(p.xy - vec2(169, 318), vec2(34, 30), 12.))); O(max(huec * .8, r2(p.xy - vec2(169, 308), vec2(126, 72), 42.)), 2) p = pr;
    O(cx(p - vec3(169, 229, 8), 9., 62., 3.), 1)
    vec3 q = vec3(ax, p.yz) - vec3(66, 318, 34); q.xy = gi(q.xy, -.05); float ta = rb(q, vec3(20, 52, 16), 6.); ta = max(ta, dot(q - vec3(20, 0, 16), normalize(vec3(1, 0, 1.1))) + 7.); ta = max(ta, dot(q - vec3(-20, 52, 0), normalize(vec3(-.7, 1, 0))) + 8.); float cu = el(vec3(ax, p.yz) - vec3(72, 262, 36), vec3(33, 27, 24)); O(un(ta, cu, 13.), 3)
    O(rb(q - vec3(-3, 10, 15.6), vec3(8, 32, 1.4), 1.2), 5) O(cz(vec3(ax, p.yz) - vec3(62, 262, 58), 2., 2., .5), 6)
    vec3 g = vec3(ax, p.yz) - vec3(103, 284, 28); g.xy = gi(g.xy, .75); float go = un(el(g, vec3(21, 17, 17)), el(g - vec3(9, 0, 0), vec3(13, 21, 20)), 5.); O(go, 4)
    float an = length(p.xy - vec2(169, 318)); O(max(abs(an - 14.) - 2.3, abs(p.z - 18.) - 2.), 7) O(max(an - 5., abs(p.z - 18.) - 2.), 7) O(rb(p - vec3(169, 401, 40.5), vec3(50, 2.4, 2.4), 1.8), 8) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { vec3 g = (vec3(ha(floor(p * 3.)), ha(floor(p.yzx * 3.)), .5) - .5); if (i == 7) return Ma(vec3(.02), .5, 0., vec3(3., .04, 2.6)); if (i == 8) return Ma(vec3(.02), .5, 0., vec3(2.2, .05, 3.2)); if (i == 5) return Ma(vec3(.42, .43, .45), .30, 1., vec3(0)); if (i == 6) return Ma(vec3(.003), .6, 0., vec3(0)); if (i == 4) return Ma(vec3(.040), .55, 0., vec3(0)); if (i == 3) return Ma(vec3(.014), .24, 0., vec3(0)); n = normalize(n + g * (i == 2 ? .10 : .05)); return Ma(i == 2 ? vec3(.011) : vec3(.014), i == 2 ? .55 : .40, 0., vec3(0)); }`},
a_boton: {t: [338, 452], z: 24, paso: .8, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); float ax = abs(p.x - 169.); vec3 pr = p; { float k = 1. + .17 * smoothstep(215., 27., p.y) * smoothstep(-20., 215., p.y) + .08 * smoothstep(330., 425., p.y); p.x = 169. + (p.x - 169.) * k; }
    float tapa = ex(r2(p.xy - vec2(169, 129), vec2(141, 102), 54.), p.z, 30., 15.); tapa = qu(tapa, ex(r2(p.xy - vec2(169, 131), vec2(128, 88), 44.), p.z - 34., 32., 10.), 4.); O(tapa, 1)
    float fondo = p.z - 4. + 16. * smoothstep(9., -9., un(r2(vec2(ax - 54. + (p.y - 110.) * .10, p.y - 104.), vec2(21, 48), 14.), length((vec2(ax - 62., p.y - 158.)) * vec2(.8, 1.)) - 32., 12.)) - 11. * exp(-pow((ax - 0.) / 17., 2.)) * smoothstep(40., 70., p.y); O(max(fondo * .7, r2(p.xy - vec2(169, 131), vec2(130, 90), 44.)), 2)
    float ba = ex(r2(p.xy - vec2(169, 325), vec2(143, 100), 60.), p.z, 42., 20.); ba = qu(ba, ex(r2(p.xy - vec2(169, 308), vec2(124, 70), 42.), p.z - 40., 24., 9.), 5.); O(ba, 1)
    float huec = p.z - 18. - 5. * smoothstep(8., 0., abs(r2(p.xy - vec2(169, 318), vec2(34, 30), 12.))); O(max(huec * .8, r2(p.xy - vec2(169, 308), vec2(126, 72), 42.)), 2) p = pr;
    O(cx(p - vec3(169, 229, 8), 9., 62., 3.), 1)
    vec3 q = vec3(ax, p.yz) - vec3(66, 318, 34); q.xy = gi(q.xy, -.05); float ta = rb(q, vec3(20, 52, 16), 6.); ta = max(ta, dot(q - vec3(20, 0, 16), normalize(vec3(1, 0, 1.1))) + 7.); ta = max(ta, dot(q - vec3(-20, 52, 0), normalize(vec3(-.7, 1, 0))) + 8.); float cu = el(vec3(ax, p.yz) - vec3(72, 262, 36), vec3(33, 27, 24)); O(un(ta, cu, 13.), 3)
    O(rb(q - vec3(-3, 10, 15.6), vec3(8, 32, 1.4), 1.2), 5) O(cz(vec3(ax, p.yz) - vec3(62, 262, 58), 2., 2., .5), 6)
    vec3 g = vec3(ax, p.yz) - vec3(103, 284, 28); g.xy = gi(g.xy, .75); float go = un(el(g, vec3(21, 17, 17)), el(g - vec3(9, 0, 0), vec3(13, 21, 20)), 5.); O(go, 4)
    float an = length(p.xy - vec2(169, 318));  O(rb(p - vec3(169, 401, 40.5), vec3(3, 3, 2.4), 2.4), 8) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { vec3 g = (vec3(ha(floor(p * 3.)), ha(floor(p.yzx * 3.)), .5) - .5); if (i == 7) return Ma(vec3(.02), .5, 0., vec3(1.6)); if (i == 8) return Ma(vec3(.02), .5, 0., vec3(1.6)); if (i == 5) return Ma(vec3(.42, .43, .45), .30, 1., vec3(0)); if (i == 6) return Ma(vec3(.003), .6, 0., vec3(0)); if (i == 4) return Ma(vec3(.50, .505, .52), .5, 0., vec3(0)); if (i == 3) return Ma(vec3(.72, .725, .74), .16, 0., vec3(0)); n = normalize(n + g * (i == 2 ? .10 : .05)); return Ma(i == 2 ? vec3(.50, .505, .52) : vec3(.70, .705, .72), i == 2 ? .55 : .40, 0., vec3(0)); }`},
m_caja: {t: [520, 330], z: 60, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(260, 166, 0); O(rb(q, vec3(230, 116, 58), 16.), 14) O(ex(r2(q.xy, vec2(218, 104), 12.), q.z - 56., 4., 1.6), 4)
    for (int i = 0; i < 2; i++) { vec3 k = q - vec3(-160. + float(i) * 112., 12, 60); float l = length(k.xy); O(ex(abs(l - 36.) - 7., k.z, 5., 2.), 3) O(max(l - 31., abs(k.z + 5.) - 3.), 1) O(ex(l - 13., k.z - 1., 3., 1.), 2) for (int j = 0; j < 3; j++) { float a = float(j) * 2.094 + .52; O(cz(k - vec3(cos(a) * 21., sin(a) * 21., -1.), 4.2, 2., .6), 12) }
        vec3 g = q - vec3(-160. + float(i) * 112., -66, 62); O(cz(g, 15. + .4 * sin(atan(g.x, g.y) * 30.), 15., 4.), 6) O(rb(g - vec3(0, -8, 15), vec3(1.2, 6, 1.), .6), 8) O(ex(abs(length(g.xy) - 21.) - 1.3, g.z + 2., 2.4, .6), i == 0 ? 16 : 13) }
    vec3 k = q - vec3(136, -8, 64); O(cz(k, 52. + .5 * sin(atan(k.x, k.y) * 60.), 24., 6.), 6) O(cz(k - vec3(0, 0, 23), 43., 2.4, 1.), 1) O(rb(k - vec3(17, -27, 26), vec3(2., 7, 1.4), .8), 8) O(ex(abs(length(k.xy) - 60.) - 1.6, k.z + 4., 2.4, .7), 16)
    O(cz(q - vec3(42, 62, 60), 15., 5., 2.), 3) O(cz(q - vec3(42, 62, 62), 10., 5., 1.), 2) for (int i = 0; i < 3; i++) O(rb(q - vec3(42, -74. + float(i) * 34., 61), vec3(13, 9, 5), 3.), i == 1 ? 7 : 1) O(min(rb(q - vec3(-170, 118, 10), vec3(26, 8, 24), 4.), rb(q - vec3(170, 118, 10), vec3(26, 8, 24), 4.)), 2) return r; }`},
p_ancha: {t: [692, 400], z: 0, lejos: 2100, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(346, 166.5, 0); q.z += -20. * q.x * q.x / 90000.; float m = ex(r2(q.xy, vec2(307, 132), 6.), q.z + 11., 12.5, 2.); O(qu(m, ex(r2(q.xy, vec2(300, 125.5), 2.), q.z - 4., 6., .5), 1.) * .92, 1) O(rb(q - vec3(0, 0, -5.6), vec3(302, 128, 5), 1.) * .92, 25) O(ex(r2(q.xy - vec2(0, 135), vec2(44, 6), 4.), q.z + 4., 6., 2.) * .92, 6)
    vec3 k = p - vec3(346, 0, -44); O(ex(length(k.xz * vec2(1, 1.5)) - 27., k.y - 326., 46., 3.) * .66, 6) vec3 g = vec3(abs(k.x), k.yz); float l = cap(g, vec3(8, 354, 0), vec3(186, 366, 78), mix(12., 6., clamp(g.x / 186., 0., 1.))); O(max(l * .9, p.y - 372.), 6) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 25) return Ma(vec3(.002), .12, 0., vec3(0)); return tipo(i, p, n, vec3(0)); }`},

raton: raton({}),
r_blanco: raton({color: "vec3(.74, .745, .76)", rueda: "vec3(.01, .42, .46)", luz: 16}),
r_diestro: raton({ancho: 101, asim: 7, cintura: 7, alto: 70}),
r_cable: raton({cable: 1, ancho: 92, cintura: 9}),
r_panal: raton({panal: 1, cintura: 8}),
r_oficina: raton({oficina: 1, ancho: 104, cintura: 1, frente: 3, largo: 180, alto: 60, color: "vec3(.012, .013, .015)"}),
r_botones: raton({ancho: 88, cintura: 6, frente: 3.4, alto: 70, juego: 1}),
r_ergo: raton({ancho: 88, cintura: 2, frente: 7, alto: 78, ergo: 1, color: "vec3(.024, .025, .027)"}),
r_vertical: {t: [300, 452], z: 60, paso: .6, g: `
float hu(vec3 p, float m) { vec3 q = p - vec3(150, 232, 0); q.xy = gi(q.xy, .10); float y = q.y / 199., w = 118. * (1. - .20 * y * y) * (y < 0. ? 1. + .30 * y : 1.); return (pow(pow(abs(q.x) / (w - m), 2.3) + pow(abs(q.y) / (196. - m), 2.6) + pow(abs(q.z) / (q.z > 0. ? 92. - m : 30.), 2.1), 1. / 2.3) - 1.) * 70.; }
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); float x = p.x - 150. - .10 * (232. - p.y), c = hu(p, 0.), es = x + 4. - 14. * sin((p.y - 30.) / 150.), cerca = smoothstep(8., 2., abs(c));
    c += 2.4 * smoothstep(2.4, 0., abs(es)) * cerca * step(0., p.z); float ju = p.y - 196. - (p.x - 200.) * .22; c += 2.2 * smoothstep(2., 0., abs(ju)) * smoothstep(26., 30., es) * cerca * step(0., p.z);
    float a = atan(p.y - 40., p.x - 190.); c += 1.1 * smoothstep(-.4, .7, cos(a * 58.)) * smoothstep(-20., -44., es) * smoothstep(120., 210., p.y) * cerca; O(c * .8, 1)
    float ti = r2(vec2(es - 15., p.y - 150.), vec2(9.5, 98.), 9.5); O(ex(ti, hu(p, 0.) - .6, 1.6, 1.2) * .8, 3) O(ex(r2(vec2(es - 15., p.y - 226.), vec2(6., 14.), 6.), hu(p, 0.) - 2., 1.4, .8) * .8, 1)
    vec3 q = p - vec3(209, 118, 66); q.xz = gi(q.xz, .5); O(rb(q, vec3(6.5, 24, 12), 6.), 6) O(rb(q - vec3(0, 0, .4), vec3(6.7, 3, 12.2), 2.), 3) return r; }`},

monitor: {t: [482, 452], z: 0, lejos: 2100, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); float ch = r2(p.xy - vec2(366, 280), vec2(88, 7), 5.); float ma = ex(min(r2(p.xy - vec2(241, 154), vec2(215, 128), 7.), ch), p.z + 13., 15., 3.2); float pa = ex(r2(p.xy - vec2(241, 153.5), vec2(198, 112.5), 1.), p.z - 4., 7., .5); O(qu(ma, pa, 1.6), 1) O(rb(p - vec3(241, 153.5, -6.6), vec3(200, 114, 5), 1.), 25)
    vec3 k = p - vec3(241, 0, -44); float co = ex(length(k.xz * vec2(1, 1.35)) - 29., k.y - 342., 74., 3.) * .74; O(co, 4) O(ex(length(k.xz * vec2(1, 1.35)) - 33., k.y - 300., 11., 4.) * .74, 1) O(un(ex(length(k.xz * vec2(1, 1.3)) - 35., k.y - 398., 9., 5.) * .74, rb(k - vec3(0, 408, 6), vec3(46, 3, 38), 3.), 8.), 1)
    float b = rb(p - vec3(241, 414, -6), vec3(101, 7, 74), 4.); b = qu(b, rb(p - vec3(241, 405, -2), vec3(88, 6, 58), 4.), 2.); O(b, 1) O(rb(p - vec3(241, 411.4, -2), vec3(86, 1., 56), .8), 6)
    for (int i = 0; i < 5; i++) O(rb(p - vec3(322. + float(i) * 17., 280.4, 2.4), vec3(4.4, 1.8, 1.), .8), 6) O(rb(p - vec3(424, 280.4, 2.4), vec3(5., 1.6, 1.), .8), 8) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 25) return Ma(vec3(.002), .11, 0., vec3(0)); return tipo(i, p, n, vec3(0)); }`},

cam: {t: [576, 452], z: 24, lejos: 2100, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec2 c = vec2(288, 122); vec3 q = p - vec3(c, 0);
    O(ex(r2(q.xy, vec2(259, 95), 36.), p.z, 24., 9.), 1) O(ex(r2(q.xy, vec2(247, 83), 26.), p.z - 14., 13., 2.), 2)
    O(cz(q - vec3(0, 0, 26), 70., 7., 3.), 6) vec2 le = lente(q - vec3(0, 0, 36), 58., vec2(1e5, 0)); if (le.x < r.x) r = vec2(le.x, le.y + 30.); O(cz(q - vec3(0, 0, 32), 46., 6., 2.), 34)
    vec2 pi_ = pinza(p, vec3(288, 214, -4), 1.34, vec2(1e5, 0)); if (pi_.x < r.x) r = vec2(pi_.x, 6.); O(cz(q - vec3(222, 58, 27), 3., 1., .4), 7) return r; }
float li(vec2 p, vec2 a, vec2 b) { vec2 q = p - a, s = b - a; return length(q - s * clamp(dot(q, s) / dot(s, s), 0., 1.)); }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 2) { vec2 q = abs(p.xy - vec2(288, 122)); float d = li(q, vec2(74, 0), vec2(208, 0)) - 1.4; d = min(d, li(q, vec2(66, 32), vec2(112, 32)) - 1.4); d = min(d, li(q, vec2(112, 32), vec2(136, 56)) - 1.4); d = min(d, li(q, vec2(136, 56), vec2(172, 56)) - 1.4); d = min(d, li(q, vec2(52, 56), vec2(80, 56)) - .9); d = min(d, li(q, vec2(80, 56), vec2(100, 74)) - .9); d = min(d, li(q, vec2(100, 74), vec2(122, 74)) - .9); d = min(d, li(q, vec2(120, 16), vec2(170, 16)) - .6); if (d < 0. && p.z > 20.) return Ma(vec3(.55), .3, 1., vec3(0)); return Ma(vec3(.006), .16, 0., vec3(0)); }
    if (i > 29) return tipo(i - 30, p, n, vec3(0)); if (i == 1) return Ma(vec3(.62, .63, .65), .34, 1., vec3(0)); if (i == 3) return Ma(vec3(.55, .56, .58), .24, 1., vec3(0)); if (i == 5) { float f = length(p.xy - vec2(288, 122)) / 39.; return Ma(mix(vec3(.012, .008, .05), vec3(.05, .012, .06), f), .05, 0., vec3(0)); } if (i == 7) return Ma(vec3(.3), .4, 0., vec3(1.5)); if (i == 4) return Ma(vec3(.012), .36, 0., vec3(0)); n = normalize(n + (vec3(ha(floor(p * 3.)), ha(floor(p.yzx * 3.)), .5) - .5) * .05); return Ma(vec3(.022), .42, 0., vec3(0)); }`},

gpu: {t: [692, 359], z: 22, lejos: 2400, paso: .6, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); float X = p.x - 368., f = X - 190. * clamp(floor(X / 190. + .5), -1., 1.); vec2 q = vec2(f, p.y - 164.); float l = length(q), a = atan(q.y, q.x);
    float c2 = max(r2(p.xy - vec2(368, 164), vec2(297, 137), 10.), (abs(X) + abs(p.y - 164.) - 404.) * .7071); float c = ex(c2, p.z, 24., 5.); c = max(c, -(p.z - 19. + 6. * smoothstep(100., 92., l)) + step(l, 100.) * 0. - 99. * step(p.z, 0.) - 40.);
    c = qu(c, cz(vec3(q, p.z - 12.), 85.5, 30., 2.), 3.); float ra = min(abs(abs(X) - 95.) - 1.4, abs(abs(p.y - 164.) - 116.) - 1.2); c = max(c, -max(ra, 20.5 - p.z) ); vec2 es = vec2(abs(abs(X) - 95.), abs(p.y - 164.)); float ve = max(r2(es - vec2(0, 118), vec2(34. - (es.y - 118.) * -.9, 11), 4.), -99.); ve = min(ve, r2(vec2(abs(X) - 250., es.y - 118.), vec2(20. - (es.y - 118.) * .8, 9), 4.)); c = max(c, -max(ve, 10. - p.z)); O(c, 1) O(ex(abs(ve - 2.4) - .9, p.z - 24., 1.2, .4), 6)
    O(cz(vec3(abs(abs(X) - 95.), es.y - 88., p.z - 23.), 3.6, 2.4, .8), 2) O(max(abs(p.y - 292.) - 1.4, max(abs(X) - 120., abs(p.z - 24.) - 1.6)), 8)
    O(ex(abs(l - 88.) - 2.2, p.z - 23., 3., 1.4), 2) if (l < 100.) { float s = 6.2831853 / 11., g = a + .000085 * l * l + .5 * s; g = mod(g, s) - .5 * s; float al = 4. + 17. * g / s, d = max(max(abs(p.z - al) - 1.1, (abs(g) - .37 * s) * max(l, 12.)), max(l - 81., 20. - l)); O(d * .62, 3) O(max(length(vec3(q, p.z + 22.)) - 44., l - 25.), 4) O(ex(l - 13., p.z - 21.5, 1., .5), 2) } O(rb(p - vec3(368, 164, -17), vec3(276, 118, 5), 2.), 5)
    float br = rb(p - vec3(66, 170, 0), vec3(4, 136, 26), 1.5); O(br, 6) O(rb(p - vec3(255, 310, -12), vec3(104, 16, 2.4), .8), 7) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 5) { float k = abs(fract(p.x / 5.) - .5); n = normalize(n + vec3((fract(p.x / 5.) - .5) * 2., 0, 0)); return Ma(vec3(.42) * smoothstep(.12, .3, k), .35, 1., vec3(0)); } if (i == 8) return Ma(vec3(.3), .4, 0., vec3(1.8)); if (i == 7) { float k = step(.32, fract(p.x / 6.4)) * step(309., p.y); return Ma(mix(vec3(.012, .02, .016), vec3(.83, .60, .26), k), .3, k, vec3(0)); } if (i == 6) { float ho = r2(vec2(mod(p.y, 15.) - 7.5, p.z), vec2(4.5, 14.), 3.); return Ma(vec3(.62) * smoothstep(-.4, .4, ho), .3, 1., vec3(0)); } if (i == 2) return Ma(vec3(.42), .24, 1., vec3(0)); if (i == 3) return Ma(vec3(.016), .30, 0., vec3(0)); if (i == 4) return Ma(vec3(.014), .26, 0., vec3(0)); n = normalize(n + (vec3(ha(floor(p * 3.)), ha(floor(p.yzx * 3.)), .5) - .5) * .05); return Ma(vec3(.020), .38, 0., vec3(0)); }`},

cascos: frente(1),

// ---------- Microfonos ----------
m_arana: {t: [230, 452], z: 34, mc: [115, 34, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(115, 0, 0); O(cy(q - vec3(0, 96, 0), 34., 66., 12.), 15) O(cy(q - vec3(0, 33, 0), 35., 7., 5.), 1) O(cy(q - vec3(0, 167, 0), 35.6, 5., 2.), 6)
    float cu = cy(q - vec3(0, 258, 0), 35., 88., 5.); cu = max(cu, -max(abs(q.y - 322.) - 1.1, 32. - length(q.xz))); O(cu, 1) O(cy(q - vec3(0, 355, 0), 33. + .5 * sin(atan(q.x, q.z) * 40.), 15., 4.), 6) O(cz(q - vec3(0, 290, 34), 2.2, 2., .6), 8)
    vec2 c = vec2(length(q.xz) - 57., 0); O(length(vec2(c.x, q.y - 192.)) - 4.2, 6) O(length(vec2(c.x, q.y - 262.)) - 4.2, 6) float a = atan(q.x, q.z), l = length(q.xz);
    float b = mod(a + .7854, 1.5708) - .7854; vec3 w = vec3(l * sin(b), q.y, l * cos(b)); O(cap(w, vec3(0, 192, 57), vec3(0, 262, 57), 4.6), 1) O(cap(w, vec3(0, 180, 57), vec3(0, 188, 57), 6.), 6) O(cap(w, vec3(0, 266, 57), vec3(0, 274, 57), 6.), 6)
    b = mod(a, 1.5708) - .7854; w = vec3(abs(l * sin(b)), q.y, l * cos(b)); O(cap(w, vec3(3, 209, 36), vec3(19, 192, 54), 2.), 7) O(cap(w, vec3(3, 245, 36), vec3(19, 262, 54), 2.), 7) O(cap(w, vec3(3, 209, 36), vec3(19, 262, 54), 1.7), 7)
    O(cap(q, vec3(0, 262, -58), vec3(0, 404, -58), 6.), 6) O(un(cy(q - vec3(0, 413, 0), 78., 8., 5.), cy(q - vec3(0, 402, -58), 13., 9., 4.), 8.), 6) return r; }`},
m_placa: {t: [250, 452], z: 40, mc: [0, 0, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(125, 0, 0); float ax = abs(q.x);
    float c = ex(r2(q.xy - vec2(0, 153), vec2(63, 126), 27.), q.z, 34., 13.); c = max(c, -max(abs(q.y - 178.) - 1.2, -(c + 2.5))); O(c, 1) O(ex(r2(q.xy - vec2(0, 103), vec2(54, 66), 20.), q.z, 35.4, 4.), 5)
    O(ex(abs(length(q.xy - vec2(0, 226)) - 25.) - 1.6, q.z - 33.4, 1.6, .5), 8) O(cz(q - vec3(0, 226, 36), 19. + .3 * sin(atan(q.x, q.y - 226.) * 40.), 11., 3.5), 6) O(rb(q - vec3(0, 213.5, 47.4), vec3(1.1, 4.5, 1.), .6), 8) O(cz(q - vec3(0, 192, 34), 2., 1.6, .5), 8)
    float u = ex(max(abs(r2(q.xy - vec2(0, 236), vec2(79, 88), 42.) + 4.) - 4., 178. - q.y), q.z, 15., 3.); O(u, 6) O(cx(vec3(ax, q.yz) - vec3(76, 190, 0), 16., 9., 3.), 1) O(cy(q - vec3(0, 352, 0), 9., 48., 2.), 6)
    O(un(cy(q - vec3(0, 411, 0), 82., 10., 6.), cy(q - vec3(0, 398, 0), 20., 9., 5.), 14.), 1) return r; }`},
m_orbe: {t: [300, 452], z: 70, mc: [150, 84, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(150, 113, 0); float e = length(q); float s = e - 86.; O(max(s, q.z - 200.), 5) O(ex(abs(length(q.yz * vec2(1, 1)) - 86.6) - 1.6, q.x, 4., 1.2), 1) O(cz(q - vec3(0, 0, 80), 21., 9., 4.), 1) O(cz(q - vec3(0, 0, 88), 6., 2., .8), 16)
    vec3 k = p - vec3(150, 0, 0); float t = cy(k - vec3(0, 226, 0), 17., 34., 5.); t = un(t, cap(k, vec3(0, 262, 0), vec3(0, 292, 0), 21.), 10.); vec3 g = vec3(abs(k.x), k.yz); float l = cap(g, vec3(0, 290, -4), vec3(100, 404, -26), 13.5); l = min(l, cap(k, vec3(0, 290, 4), vec3(0, 398, 82), 13.5)); O(un(t, l, 16.), 1) O(min(length(g - vec3(108, 413, -28)) - 12., length(k - vec3(0, 407, 88)) - 11.), 2) return r; }`},
m_radio: {t: [330, 452], z: 40, mc: [0, 0, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(150, 134, 10); q.xy = gi(q.xy, .92); float l = length(q.xz);
    O(un(cy(q - vec3(0, -76, 0), 45., 36., 24.), cy(q - vec3(0, -52, 0), 44., 14., 4.), 3.), 23) O(cy(q - vec3(0, -34, 0), 46.5, 5., 2.), 6) float c = cy(q - vec3(0, 30, 0), mix(45., 40., smoothstep(0., 100., q.y)), 66., 12.); c = max(c, -max(abs(q.y - 62.) - 1., 36. - l)); O(c, 1)
    vec3 f = q; f.xz = gi(f.xz, -.35); O(rb(f - vec3(0, 6, 43.6), vec3(4., 26, 1.8), 1.6), 13) O(cy(q - vec3(0, 104, 0), 12., 14., 3.), 6)
    vec3 k = p - vec3(214, 0, 0); O(cx(vec3(q.x, q.y - 34., q.z) , 9., 58., 3.), 6) O(ex(max(abs(length(q.xy - vec2(0, 34)) - 57.) - 4., -q.x + 4.), q.z, 12., 3.), 1) O(cap(k, vec3(-12, 200, 0), vec3(-12, 250, 0), 9.), 6) O(cy(k - vec3(-12, 268, 0), 14., 20., 4.), 1) O(cy(k - vec3(-12, 342, 0), 7., 62., 1.), 6) O(un(cy(k - vec3(-12, 412, 0), 74., 10., 6.), cy(k - vec3(-12, 398, 0), 15., 9., 5.), 12.), 1) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 23) { vec3 q = p - vec3(150, 134, 10); q.xy = gi(q.xy, .92); vec4 m = malla(vec2(atan(q.x, q.z) * 44., q.y), 3.4); n = normalize(n + vec3(m.xy, 0) * (1. - m.z)); return Ma(mix(vec3(.07), vec3(.002), m.z), .32, .85 * (1. - m.z), vec3(0)); } return tipo(i, p, n, vec3(0)); }`},
m_estudio: {t: [230, 452], z: 40, mc: [115, 45, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(115, 0, 0); O(cap(q, vec3(0, 70, 0), vec3(0, 142, 0), 43.), 5) O(cy(q - vec3(0, 91, 0), 45., 3., 1.4), 6) O(ex(max(abs(q.x) - 3., abs(q.y - 84.) - 56.), length(vec2(q.x, max(length(vec2(q.z, min(q.y - 70., 0.))), 0.))) - 43.4, 1.6, 1.), 6) O(cy(q - vec3(0, 146, 0), 46., 5., 2.), 6)
    float c = cy(q - vec3(0, 214, 0), mix(45., 40., smoothstep(190., 282., q.y)), 68., 14.); O(c, 6) O(cz(q - vec3(0, 226, 42), 13. + .3 * sin(atan(q.x, q.y - 226.) * 36.), 7., 2.6), 1) O(rb(q - vec3(0, 217, 48.6), vec3(1., 3., 1.), .6), 8) O(cz(q - vec3(0, 176, 44.4), 2.6, 1.6, .5), 16) O(ex(abs(length(q.xy - vec2(0, 226)) - 17.) - .8, q.z - 40., 3.6, .5), 3)
    O(cy(q - vec3(0, 291, 0), 24., 12., 4.), 1) O(cy(q - vec3(0, 344, 0), 7., 50., 1.), 3) O(cy(q - vec3(0, 322, 0), 11. + .3 * sin(atan(q.x, q.z) * 24.), 9., 2.), 1) O(un(cy(q - vec3(0, 411, 0), 76., 10., 6.), cy(q - vec3(0, 397, 0), 15., 9., 5.), 12.), 1) return r; }`},
m_mano: {t: [190, 452], z: 30, mc: [95, 46, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(95, 0, 0); O(un(el(q - vec3(0, 77, 0), vec3(49, 50, 49)), cy(q - vec3(0, 104, 0), 42., 14., 8.), 8.), 24) O(cy(q - vec3(0, 82, 0), 50.4, 5., 2.4), 6) O(cy(q - vec3(0, 124, 0), 36., 7., 3.), 6)
    float R = mix(33., 20., smoothstep(126., 300., q.y)) - 2. * smoothstep(300., 420., q.y); float c = max(length(q.xz) - R, abs(q.y - 272.) - 146.) * .9; O(c, 14) O(cy(q - vec3(0, 412, 0), 19., 12., 3.), 6) O(rb(q - vec3(0, 212, 26), vec3(9, 24, 4), 4.), 1) O(rb(q - vec3(0, 206, 30), vec3(5, 9, 4.), 2.), 3) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 24) { vec4 m = malla(vec2(atan(p.x - 95., p.z) * 46., p.y), 3.2); n = normalize(n + vec3(m.xy, 0) * (1. - m.z)); return Ma(mix(vec3(.55), vec3(.01), m.z), .28, 1. - m.z, vec3(0)); } return tipo(i, p, n, vec3(0)); }`},
m_retro: {t: [270, 452], z: 50, mc: [0, 0, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(135, 0, 0); float c = cap(q, vec3(0, 88, 0), vec3(0, 226, 0), 61.); float ra = max(max(abs(mod(q.y - 40., 17.) - 8.5) - 3.6, q.y - 158.), 44. - q.y); ra = max(ra, 52. - length(q.xz)); ra = max(ra, 5. - abs(q.x)); O(max(c, -ra), 3) O(cap(q, vec3(0, 88, 0), vec3(0, 226, 0), 53.), 1)
    O(cz(q - vec3(0, 206, 58), 13., 7., 3.), 1) O(ex(abs(length(q.xy - vec2(0, 206)) - 16.) - 1.4, q.z - 59., 3., .6), 3) O(cz(q - vec3(0, 206, 65), 2.4, 1.6, .5), 16) O(cz(q - vec3(0, 244, 56), 6., 6., 2.), 1)
    vec3 g = vec3(abs(q.x), q.yz); float l = cap(g, vec3(30, 268, -10), vec3(96, 408, -30), mix(15., 9., smoothstep(270., 410., q.y))); l = min(l, cap(q, vec3(0, 276, 26), vec3(0, 402, 88), mix(15., 9., smoothstep(270., 400., q.y)))); O(l * .92, 3) O(min(length(g - vec3(98, 413, -31)) - 11.5, length(q - vec3(0, 407, 91)) - 11.5), 2) return r; }`},
m_brazo: {t: [250, 452], z: 36, mc: [96, 38, 0], g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(96, 0, 0); O(max(cap(q, vec3(0, 66, 0), vec3(0, 200, 0), 39.), q.y - 136.), 5) O(max(cap(q, vec3(0, 66, 0), vec3(0, 200, 0), 39.6), 136. - q.y), 1) O(cy(q - vec3(0, 137, 0), 40.4, 2.4, 1.), 6) O(cy(q - vec3(0, 214, 0), 37.6, 3., 1.), 17) O(cz(q - vec3(0, 176, 37), 9., 6., 2.), 6) O(cz(q - vec3(0, 154, 38.6), 2., 1.6, .5), 8)
    O(cx(p - vec3(142, 172, 0), 13., 12., 3.), 6) float a = bz(p, vec3(154, 172, 0), vec3(178, 176, 0), vec3(176, 222, 0), 8.5); a = min(a, bz(p, vec3(176, 220, 0), vec3(172, 290, 0), vec3(132, 312, 0), 8.5)); a = min(a, bz(p, vec3(134, 311, 0), vec3(112, 328, 0), vec3(114, 402, 0), 8.5)); O(a, 1) O(cy(p - vec3(114, 340, 0), 11.5, 10., 3.), 6) O(un(cy(p - vec3(118, 412, 0), 74., 9., 6.), cy(p - vec3(114, 398, 0), 16., 9., 5.), 12.), 1) return r; }`},
// ---------- Camaras ----------
c_barra: {t: [500, 452], z: 30, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(250, 92, 0); float b = ex(r2(q.yz * vec2(1, 1.25), vec2(64, 56), 50.), q.x, 223., 24.) * .85; O(b, 1) float ax = abs(q.x); O(max(b - 1.6, ax - 118.), 4) O(max(abs(b) - 2.4, abs(ax - 121.) - 1.6), 3) O(max(b - .9, max(abs(ax - 168.) - 34., abs(q.y) - 38.)), 5)
    vec3 l = q - vec3(0, 0, 44); r = lente(l, 41., r); O(cz(q - vec3(-84, 0, 45), 3., 2.4, .6), 8) O(cz(q - vec3(84, 0, 45), 2.4, 2.4, .6), 6) return pinza(p, vec3(250, 150, -4), 1.64, r); }`},
c_redonda: {t: [340, 452], z: 40, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(170, 142, 0); O(cz(q, 116., 28., 15.), 1) O(ex(abs(length(q.xy) - 82.) - 9., q.z - 27., 3.4, 1.6), 8) O(cz(q - vec3(0, 0, 26), 68., 7., 3.), 4) O(ex(abs(length(q.xy) - 101.) - .7, q.z - 28., 1.4, .4), 6) r = lente(q - vec3(0, 0, 34), 38., r); O(cz(q - vec3(0, -54, 33), 2.4, 1.6, .5), 16) return pinza(p, vec3(170, 244, -4), .98, r); }`},
c_capsula: {t: [420, 452], z: 34, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(210, 126, 0); float b = ex(r2(q.xy, vec2(184, 100), 98.), q.z, 34., 26.); O(b, 14) O(ex(r2(q.xy - vec2(-46, 0), vec2(112, 48), 48.), q.z - 31., 5.6, 2.4), 4) r = lente(q - vec3(-94, 0, 37), 37., r); for (int i = 0; i < 9; i++) O(cz(q - vec3(8. + float(i % 3) * 14., -14. + float(i / 3) * 14., 36.6), 3.2, 1.4, .6), 6) O(cz(q - vec3(-36, 0, 36.6), 3., 1.4, .5), 8) return pinza(p, vec3(210, 210, -4), 1.22, r); }`},
c_cuadro: {t: [300, 452], z: 40, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(150, 134, 0); O(ex(r2(q.xy, vec2(106, 108), 38.), q.z, 32., 16.), 1) O(ex(r2(q.xy, vec2(95, 97), 30.), q.z - 29., 5., 2.4), 10) O(cz(q - vec3(0, -8, 32), 62., 5., 2.), 4) r = lente(q - vec3(0, -8, 38), 46., r); O(cz(q - vec3(70, -74, 34), 3., 2., .5), 8) return pinza(p, vec3(150, 228, -4), 1.09, r); }`},
c_ptz: {t: [330, 452], z: 50, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(165, 0, 0); float b = ex(r2(q.xz, vec2(122, 82), 62.), q.y - 366., 58., 16.); b = max(b, -max(abs(q.y - 330.) - 1.2, -(r2(q.xz, vec2(118, 78), 58.)))); O(b, 1) O(rb(q - vec3(0, 384, 81.6), vec3(22, 2., 2.), 1.5), 16) O(cy(q - vec3(0, 300, 0), 62., 11., 4.), 6)
    vec3 k = q - vec3(82, 190, 0); float a = un(rb(k, vec3(17, 98, 36), 14.), rb(q - vec3(24, 280, 0), vec3(74, 15, 36), 13.), 22.); O(a, 14) O(cx(q - vec3(100, 134, 0), 27., 5., 2.), 6)
    vec3 h = q - vec3(-26, 128, 12); h.xz = gi(h.xz, .20); O(ex(r2(h.xy, vec2(88, 96), 40.), h.z, 60., 22.), 1) O(ex(abs(r2(h.xy, vec2(76, 84), 32.)) - 2.4, h.z - 60., 2., .8), 7) O(ex(r2(h.xy, vec2(72, 80), 30.), h.z - 58., 3., 1.), 4) r = lente(h - vec3(0, 0, 64), 46., r); O(cz(h - vec3(48, -58, 61), 3., 1.8, .5), 8) return r; }`},
// ---------- Pantallas: la zona util es siempre 396x225, centrada y a 41 del borde ----------
p_v: {t: [482, 452], z: 0, lejos: 2100, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(241, 153.5, 0); float m = ex(r2(q.xy, vec2(204, 118.5), 4.), q.z + 11., 12.5, 1.8); O(qu(m, ex(r2(q.xy, vec2(198, 112.5), 1.), q.z - 4., 6., .5), 1.), 1) O(rb(q - vec3(0, 0, -5.6), vec3(199, 114, 5), 1.), 25) O(ex(r2(q.xy - vec2(0, 121), vec2(38, 6), 4.), q.z + 4., 6., 2.), 1) O(rb(q - vec3(0, 124.6, 2.), vec3(14, 1.2, 1.4), .8), 7)
    vec3 k = p - vec3(241, 0, -44); O(ex(r2(k.xy - vec2(0, 330), vec2(24. - (k.y - 330.) * .05, 78), 9.), k.z, 13., 6.), 1) O(rb(k - vec3(0, 340, 13), vec3(3., 48, 1.6), 1.2), 7) vec3 g = vec3(abs(k.x), k.yz); float l = cap(g, vec3(6, 400, 0), vec3(128, 416, 92), mix(13., 6.5, clamp(g.x / 128., 0., 1.))); l = min(l, cap(k, vec3(0, 402, 0), vec3(0, 408, -60), 12.)); O(max(l * .9, p.y - 424.), 6) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 25) return Ma(vec3(.002), .12, 0., vec3(0)); return tipo(i, p, n, vec3(0)); }`},
p_alas: {t: [660, 452], z: 0, lejos: 2100, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(330, 153.5, 0); float m = ex(r2(q.xy, vec2(208, 122), 5.), q.z + 11., 13., 2.4); O(qu(m, ex(r2(q.xy, vec2(198, 112.5), 1.), q.z - 4., 6., .5), 1.), 1) O(rb(q - vec3(0, 0, -5.6), vec3(199, 114, 5), 1.), 25)
    vec3 w = vec3(abs(q.x), q.yz) - vec3(210, 0, 0); w.xz = gi(w.xz, .72); O(ex(r2(w.xy - vec2(58, -2), vec2(56, 122. - w.x * .05), 5.), w.z, 4., 1.6), 1) O(ex(r2(w.xy - vec2(58, -2), vec2(49, 114.), 4.), w.z - 3.4, 1.2, .5), 10) O(cy(w - vec3(2, -60, 0), 5., 22., 2.), 6) O(cy(w - vec3(2, 60, 0), 5., 22., 2.), 6)
    vec3 k = p - vec3(330, 0, -46); O(ex(length(k.xz * vec2(1, 1.5)) - 27., k.y - 336., 74., 3.) * .7, 1) O(cy(k - vec3(0, 300, 0), 29., 5., 2.), 7) float b = rb(p - vec3(330, 413, -8), vec3(98, 7, 70), 5.); O(b, 1) O(rb(p - vec3(330, 405.6, -8), vec3(86, 1.4, 58), 1.), 6) O(un(cy(p - vec3(492, 412, 24), 24., 8., 5.), cy(p - vec3(492, 402, 24), 11., 6., 2.), 4.), 1) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 25) return Ma(vec3(.002), .12, 0., vec3(0)); return tipo(i, p, n, vec3(0)); }`},
// ---------- Laptop: su pantalla util es 400x250, a 100 y 40 del borde ----------
l_laptop: {t: [600, 452], z: 0, lejos: 2100, alto: 230, paso: .8, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(300, 165, 0); float m = ex(r2(q.xy, vec2(211, 137), 11.), q.z + 6., 6., 2.); O(qu(m, ex(r2(q.xy, vec2(204, 129.5), 6.), q.z - 3., 4., .5), 1.), 26) O(rb(q - vec3(0, 0, -5.), vec3(205, 130.5, 4.5), 1.), 25) O(cz(q - vec3(0, -127, -1.), 1.8, 1., .3), 11)
    O(cx(p - vec3(300, 306, -5), 7., 168., 2.), 1) vec3 d = p - vec3(300, 309, 0); d.yz = gi(d.yz, .41); O(rb(d - vec3(0, 7, 104), vec3(214, 6.5, 104), 5.), 26) float t = rb(d - vec3(0, 1.6, 68), vec3(190, 2., 55), 2.); O(t, 4)
    vec2 c = vec2(d.x / 27. + 7., (d.z - 16.) / 21.); vec2 k = clamp(floor(c), vec2(0), vec2(13, 4)); vec2 e = (c - k - .5) * vec2(27., 21.); O(rb(vec3(e.x, d.y + 1.4, e.y), vec3(12., 2.2, 9.), 2.), 1) O(ex(r2(d.xz - vec2(0, 164), vec2(62, 33), 5.), d.y - .3, 1., .3), 6) return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 25) return Ma(vec3(.002), .12, 0., vec3(0)); if (i == 26) { n = gr(n, p, .03); return Ma(vec3(.42, .43, .45), .36, 1., vec3(0)); } return tipo(i, p, n, vec3(0)); }`},
// ---------- Audifonos ----------
a_lado: {t: [330, 452], z: 40, paso: .8, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(180, 296, 0); vec2 g = vec2((p.z + 118.) , p.y - 214.); float a = length(g / vec2(118, 184)), d = a * (a - 1.) / max(length(g / vec2(118. * 118., 184. * 184.)), 1e-4); if (a < .5) d = -60.; O(ex(max(abs(d) - 7., p.y - 226.), q.x, 27., 6.), 1) O(ex(max(abs(d + 13.) - 9., p.y - 130.), q.x, 31., 9.), 2) O(ex(max(abs(d - 7.4) - .7, abs(p.y - 170.) - 36.), q.x, 10., .6), 6)
    O(rb(p - vec3(180, 224, -4), vec3(13, 34, 6), 4.), 3) float cu = ex(r2(q.xy, vec2(88, 104), 82.), q.z + 16., 32., 20.); O(cu, 1) O(ex(r2(q.xy, vec2(98, 114), 90.), q.z + 62., 26., 22.), 2) float l = length(q.xy); O(ex(abs(l - 60.) - 2., q.z - 15., 3., 1.2), 6) O(cz(q - vec3(0, 0, 13), 56., 7., 4.), 1) O(ex(max(abs(l - 44.) - .9, -99.), q.z - 20., 1., .4), 7) O(cz(q - vec3(0, 0, 17), 27., 6., 4.), 6)
    O(cz(q - vec3(-58, 66, 8), 15., 13., 4.), 1) float b = bz(p, vec3(122, 362, 16), vec3(96, 392, 30), vec3(62, 398, 44), 5.); O(b, 2) O(cap(p, vec3(58, 398, 45), vec3(40, 397, 48), 11.5), 10) O(rb(q - vec3(86, 20, -10), vec3(4, 14, 5), 2.), 6) return r; }`},
a_frente: frente(0),
o_altavoz: {t: [420, 452], z: 60, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = vec3(abs(p.x - 210.), p.yz) - vec3(98, 226, 0); O(rb(q, vec3(84, 194, 58), 12.), 1) vec3 w = q - vec3(0, 62, 58); float l = length(w.xy); O(ex(abs(l - 68.) - 5., w.z, 4., 2.), 6) O(length(vec2(l - 54., w.z - 1.)) - 9., 2) O(max(l - 48., abs(w.z + 16. - l * .34) - 1.6), 4) O(length(w - vec3(0, 0, -20)) - 24., 1)
    vec3 t = q - vec3(0, -92, 58); l = length(t.xy); O(ex(abs(l - 40.) - 3., t.z, 3.4, 1.6), 6) O(max(l - 38., abs(t.z + 5. - l * .16) - 1.4), 1) O(length(t - vec3(0, 0, -6)) - 15., 3) O(cz(q - vec3(0, 164, 58), 2.4, 1.6, .5), 16) return r; }`},
// ---------- Placa base ----------
b_placa: {t: [420, 452], z: 30, g: `
vec2 mapa(vec3 p) { vec2 r = vec2(1e5, 0); vec3 q = p - vec3(210, 224, 0); vec2 aq = abs(abs(q.xy) - vec2(0, 0));
    float pl = rb(q - vec3(0, 0, -6), vec3(186, 194, 3.4), 2.); pl = max(pl, -(length(aq - vec2(175, 183)) - 4.6)); O(pl, 1) O(cz(vec3(aq - vec2(175, 183), p.z + 2.6), 7.6, .8, .3) , 2) if (length(aq - vec2(175, 183)) < 5.) { r.x = max(r.x, -(length(aq - vec2(175, 183)) - 4.6)); }
    O(rb(p - vec3(64, 112, 12), vec3(36, 80, 17), 5.), 3) O(rb(p - vec3(64, 112, 29.4), vec3(26, 70, .9), .5), 9)
    vec3 h = p - vec3(186, 54, 10); float al = rb(h, vec3(74, 20, 15), 4.); al = max(al, -max(abs(mod(h.x + 5., 10.) - 5.) - 1.5, 3. - h.z)); O(al, 4)
    vec3 s = p - vec3(186, 146, 0); O(rb(s, vec3(43, 47, 3.4), 3.), 5) O(rb(s - vec3(0, 0, 3.), vec3(34, 36, 2.6), 3.), 6) O(rb(s - vec3(0, 0, 5.8), vec3(24, 26, 1.1), 2.), 2) O(cap(s, vec3(47, -38, 5), vec3(47, 40, 5), 1.5), 2)
    O(cz(vec3(p.x - 132., mod(p.y - 104. + 6., 13.) - 6., p.z - 4.) + vec3(0, 0, 0), 4.6, 8., 1.) + step(76., abs(p.y - 146.)) * 0. + max(abs(p.y - 146.) - 45., 0.), 7)
    vec3 m = p - vec3(276, 142, 3); m.x -= 15. * clamp(floor(m.x / 15. + .5), 0., 3.); O(max(rb(m, vec3(5.2, 98, 9), 1.4), -rb(m - vec3(0, 0, 8), vec3(1.7, 90, 7), .3)), 5) O(rb(vec3(m.x, abs(m.y) - 98., m.z - 3.), vec3(5.6, 6, 10), 1.6), 8)
    vec3 c = p - vec3(372, 146, 4); O(max(rb(c, vec3(8, 46, 11), 1.6), -max(rb(vec3(mod(c.xy + 3.7, 7.4) - 3.7, c.z - 11.), vec3(2.6, 2.6, 9), .5), rb(c, vec3(7.2, 44.6, 20), .1))), 5)
    vec3 x = p - vec3(152, 270, 4); O(max(rb(x, vec3(104, 7.5, 11), 1.8), -rb(x - vec3(0, 0, 8), vec3(97, 1.9, 9), .3)), 2) O(rb(x - vec3(112, 0, 0), vec3(8, 6, 8), 2.), 8)
    vec3 y = p - vec3(152, 384, 3); O(max(rb(y, vec3(104, 6.6, 9), 1.6), -rb(y - vec3(0, 0, 7), vec3(97, 1.8, 7), .3)), 5)
    vec3 d = p - vec3(150, 327, 4); float di = rb(d, vec3(116, 25, 9), 4.); di = max(di, -max(abs(mod(d.x + d.y * .6 + 9., 18.) - 9.) - .8, 7.6 - d.z)); O(di, 4) O(cz(d - vec3(104, 0, 9), 4., 1., .4), 2)
    vec3 e = p - vec3(330, 332, 5); float ch = rb(e, vec3(42, 46, 11), 5.); float li = abs(e.x * .8 + e.y * .6 + 14.) - 1.5; ch = max(ch, -max(li, 9.6 - e.z)); O(ch, 4) O(max(rb(e, vec3(38, 42, 9.8), 3.), li + .3), 10)
    vec3 w = p - vec3(384, 268, 4); w.y -= 21. * clamp(floor(w.y / 21. + .5), 0., 1.); O(rb(w, vec3(9, 8.6, 8), 1.6), 5)
    vec3 k = p - vec3(276, 407, 1); k.x -= 26. * clamp(floor(k.x / 26. + .5), 0., 3.); O(rb(k, vec3(10, 4.6, 4), .8), 5) k.xy = vec2(mod(k.x + 2.4, 4.8) - 2.4 , abs(k.y) - 2.2); O(max(rb(k, vec3(.7, .7, 9), .2), abs(p.x - 276. - 26. * clamp(floor((p.x - 276.) / 26. + .5), 0., 3.)) - 9.), 2)
    return r; }
Ma mate(int i, vec3 p, inout vec3 n) { if (i == 1) { vec2 u = p.xy / 7.; float a = step(.80, fract(u.x + floor(u.y / 9.) * .37)) * step(.35, ha(vec3(floor(u.x), floor(u.y / 9.), 3.))) ; return Ma(vec3(.013, .014, .017) + a * vec3(.012), .36, 0., vec3(0)); } if (i == 2) return Ma(vec3(.56), .26, 1., vec3(0));
    if (i == 3) { n = gr(n, p, .03); return Ma(vec3(.026), .44, 0., vec3(0)); } if (i == 9) return Ma(vec3(.045), .3, 1., vec3(0)); if (i == 4) { n = normalize(n + vec3(0, (ha(vec3(floor(p.y * 3.), 1, 1)) - .5) * .12, 0)); return Ma(vec3(.21, .215, .23), .34, 1., vec3(0)); }
    if (i == 6) return Ma(vec3(.40), .30, 1., vec3(0)); if (i == 7) return Ma(p.z > 11.4 ? vec3(.45) : vec3(.03), .3, p.z > 11.4 ? 1. : 0., vec3(0)); if (i == 8) return Ma(vec3(.10), .4, 0., vec3(0)); if (i == 10) return Ma(vec3(.3), .4, 0., vec3(1.5, .06, .22)); return Ma(vec3(.018), .34, 0., vec3(0)); }`},
// ---------- Teclados ----------
t_tkl: teclado(546, 236, 26, 0, .90, {hasta: 18.3, resto: 0}),
t_75: teclado(500, 236, 26, .035, .93, {comp: 1, luz: 0, gris: 1}),
t_60: teclado(466, 206, 26, .03, .94, {hasta: 15, desde: 1, resto: 0}),
t_oficina: teclado(692, 226, 26, .05, .90, {luz: 0, baja: 1, resto: 0}),
t_blanco: teclado(546, 236, 26, 0, .90, {hasta: 18.3, resto: 0, blanco: 1}),
t_reposo: teclado(692, 330, 26, 0, .58, {reposo: 1}),

teclado: teclado(692, 240, 26, 0, .82),
teclado_grande: teclado(2176, 734, 0, .035, .80),
};
