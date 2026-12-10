# Experiments: Duraiswami's matched core, exactly

The matched core of Duraiswami (arXiv 2609.17642, Section 7) is the leading-order system of OpenAI 2026, eq. (4.13).
It is in the paper's profile variables, solved from data on the axis, and joined to the heat exterior by a blend psi.
The goal is to show that the system, the family and the six matching functions stored here are the paper's. They are
exact relations, with no number in the comparison.

## Rules for every experiment

- Nothing sums an infinite thing. A series is the rule that gives its coefficient of order k. A coefficient
  comes only where an ask needs one. No cut stops a series at an order, no sum runs to a length, and no value has a
  fixed number of places.
- A function that is not a polynomial is a symbolic term with the exact relations that define it. Nothing evaluates
  it. Examples are the core's fields as functions of X, psi, w, E1 and e^(-1/s).
- A check passes or fails only where the answer is exact: an identity reduces to 0 or it does not. A check of an
  identity over the orders of a series is at a general order k, never for k up to a bound.
- No printed decimal of the paper enters. The paper rounds its numbers, and a comparison with them is not exact.
- Each form and each reduction goes whole to `records/`, tracked and committed with the work.

## 0. What the tree holds

`record` and `run_cfg` write and read.

## 1. Series represented by their rule

A series in X is the sum over k of its entries a_k X^k. An expression in the entries at a general order k is a sum of
parts.

A part is a factor times one entry at k plus a fixed shift, or a Cauchy product. The Cauchy product is the sum
over i of a factor times one entry at i and one at k + c - i. An entry at a negative order is 0. A factor is a
polynomial in eta, h, k and i over a power of L. An entry carries a derivative in eta of its field. Each
expression has one normal form, and two are equal exactly when their difference is 0.

The operations are X f, d/dX, X d/dX, the product of two series, and a shift of k. Also the eta operators
L^-1, eta, d = 1 - eta^2 and d/deta.

Check (`core_rule`): these are 0 at a general k:
- d/dX (f g) - (f' g + f g');
- X d/dX (f g) - (X f' g + f X g');
- d/deta (f g) - (f_eta g + f g_eta);
- d/deta (L^-1 f) - L^-1 f_eta - 4 h eta L^-2 f.

## 2. The core at every order

The system of OpenAI 2026, eq. (4.13), in the paper's variables with nu = 1, A = 1/2 + h and D = 1/2 - h:

    T_{-(A+1/2)} F + v0 (X F_X + F) + U Z_{-(A+1/2)} F - 2 (X F)_XX = 0,
    T_{-A} U + X v0 U_X + U Z_{-A} U + Z_{-2A} Pi - 2 (X U_X)_X = 0,
    (X v0)_X = L^-1 (2 A eta U - d U_eta + 2 eta X U_X),   Pi_X = F^2,
    T_b f = L^-1 (-b f + D eta f_eta + X f_X),   Z_b f = L^-1 (2 b eta f + d f_eta - 2 eta X f_X),

and the rule of the paper's eqs. (17) and (18) for F_(k+1), U_(k+1), v_k and P_(k+1).

Check (`core_rule`): take the coefficient of X^k of each of the four equations from the system by the operations
of 1. It equals the rule's at a general k, and thus the rule solves the system at each order at once. With one part of
the rule changed, it does not. The rule takes F_0 and P_0 even in eta and U_0 odd to F_k and P_k even and U_k odd at
each k.

## 3. Symbolic functions and their relations

F, U, v0 and Pi as functions of (X, eta), psi, w, E1 and e^(-1/s) are symbolic terms. Each has the relations that
define it: the system of 2, psi' = psi (1 - 2 s) / (s (1 - s))^2, Kummer's equation for w, and E1' = -e^(-x) / x. An integral
of a product of symbolic functions is a symbolic term of its own. It has its derivative, and the relation that
integration by parts gives.

An expression has one normal form (`jet_rule`). In it, eta^2 becomes 1 - d, and the powers of X, d and 2 keep
exponents a + b h. Each derivative that a relation reaches goes through it.

Check (`matching_rule`): take the exterior F_ext = (c / sqrt 2) (2d)^(-1-h) w(X / (2d)), with Kummer's equation
for w. It solves T_{-(A+1/2)} F - 2 (X F)_XX = 0 exactly, and X F_ext does not.

## 4. The six matching functions

The net torque X tau_theta(X_b), the net force sqrt(X) tau_z(X_b), and M(inf), J(inf), S(inf) with the exterior
tail off. Also int_0^inf (H - H_pow) dX. Each is an exact form in the symbolic terms of 3.

Check (`matching_rule`): let V = X v0, and let V_X = L^-1 (2 A eta U - d U_eta + 2 eta X U_X) and Pi_X = F^2
define V and Pi. The torque int X R_theta and the force int R_z each equal a boundary bracket and a local integrand,
for any F and U. With one part changed, they do not.

These hold with Kummer's equation:
- the tail of H, int (z w - z^(-h)) dz = (z^2 (w' - w) + z^(1-h)) / (h - 1);
- the tail of S, int X F_ext^2 dX = -c^2 X^(-2h) / (4h) + (c^2 / 2) (2d)^(-2h) int (z w^2 - z^(-1-2h)) dz;
- int H_pow dX = sqrt 2 c X^(1-h) / (1 - h).

The tail of H with h - 2 in place of h - 1 does not. No order of the core and no length of a blend enters.

## 5. The pressure datum

The datum Pi_0 = G(Pi_0) is a relation on a symbolic function Pi_0 of eta, and nothing takes it by steps. Whether
it has exactly one solution is the lemma of the workbook's chapter on terms to put back. G reads the core out to X_b.
The first thing that the lemma needs is a radius in X that the core's series provably reaches, with each bound of the
proof exact.

Check (`core_radius`): take the ellipses E_rho over the segment [-1, 1], one scale per order,
|f|_k = sup ||f||_rho (rho0 - rho)^k. On them, the rule of 2 bounds |F_k|_k, |U_k|_k, |P_k|_k and |v_k|_(k+1) order by
order from the data: a witness, exact to an order N. Two inequalities at N carry x_k <= B r^-k / (k + 1) to each order
past N, and the series reaches X < r (rho0 - rho_min).

The derivative d f' stays fixed at the feet eta = -1 and eta = +1, where d is 0. (1 - eta^2) T_m' = m (T_(m-1) -
T_(m+1)) / 2 bounds it with no rho_min. That bound proves three to nine times the radius that the bound through f'
alone does.

A witness of one bound per order grows by one ratio from its first orders, and the proof reaches that ratio. Each
order loses Delta in eta. Any ellipse of the cfg proves a radius near 1/10, where the ask is X_b near 2.

The witness by weights keeps each order apart as its Chebyshev weights, f_k with F_k = f_k / L^(2k). A derivative
scales mode m by m, a product is a sum over modes, and no ellipse goes through the orders. A read of one comes only
where the order has its bound, sum |f_(k,m)| rho^m. The magnitudes of the weights prove about three times the radius
of the bounds. The exact weights keep each cancellation. On E_2 they shrink by a ratio near 5 an order, the series'
own X near 2.5 on that ellipse.

The proof on one ellipse: the rule fixes the length of the weights of each order. It is at max
g0 + (g0 + 4) k + 1 for the data's degree g0. On E_rho a derivative costs that length times 2 rho / (rho^2 - 1), or (rho + 1/rho) / 2 at the
feet. No ellipse goes away, and the proof reaches X < r / l^2 on E_rho itself.

The Cauchy sums split at an order N0. A part with one index below N0 reads the exact weights. Only a part with both
indices at N0 or past it reads the bound. At N = 24 it proves X < 0.95 on E_(3/2) and X < 0.75 on E_2. There the exact
weights shrink by a ratio near 3.5 an order on E_(3/2), the series' own X past 3 on that ellipse.

The parts linear in the order past N fall as 1 / N. The largest of them is the transport U_0 d F_k', with its
derivative charged at the whole length of the weights of F_k. Read them as amplitudes in [0, 1] over the place
t = m / G_k in [0, 1]. The exact weights then sit near t = 0.11 on E_(3/2), 0.2 on E_2 and 0.35 on E_3, at each order
that the record holds. Thus the length charges a derivative about ten times what the weights ask on E_(3/2).

Take a bound past N of the binomial shape binom(k + m, m) s^-m r^-k, whose mean mode grows as k. It does not hold
in the Chebyshev weights. D eta F_k' reaches each lower mode, and below the bound's peak the bound rises with m. At mode 0 the
bound grows as (s rho / (s rho - 1))^k.

The carry: the exact weights to N at their magnitudes, carried past N mode by mode by the magnitudes of the rule.
Each carried order bounds the exact one where its weight sits, with no shape assumed. Each rounds up to a multiple of
2^-bits. Carried from N = 24 to 36, it proves X < 1.18 on E_(1.1), X < 1.24 on E_(5/4) and
X < 1.14 on E_(3/2).

The first carried order gives up each cancellation of its step at once, about ten times the exact one. Past it,
the carried weights shrink by about 2.3 an order on E_(1.1), where X = 2 asks 2.09. The parts of the proof that read
the bound, B_w / 4 and B_u beta / 4, do not fall with N. The orders just past the split set B_u, and a split near
N / 2 takes them out of it. The parts linear in the order fall as 1 / N.

The carry on the device: past the exact orders, each weight that the carry reads is a multiple of 2^-bits. The
magnitudes of the exact orders round up as they enter, and the Cauchy sums of an order are integer sums. The device
takes them modulo primes below 2^31. The host reads them back whole by the Chinese remainder theorem, and the rest of
each order stays on the host. To the host's carry it is the same to the last bit.

Carried to N = 100 and split at 50, the proof gives X < 2.08 on E_(1.1), X < 2.04 on E_(5/4) and X < 1.82 on
E_(3/2). That is the radius X_b near 2 that the lemma reads. Each witness is in `lean/CoreRadius/Record.lean`. The
questions left:

- The loss in eta comes from U d F_eta, a transport in eta. Along the flow of that transport, no derivative goes away.
- The series continued from a point X_0 inside the radius: does the scale of ellipses start again there, or
  does each center lose Delta again?

## 6. The paper's system against this one

The paper's text (arXiv 2609.17642v1) holds:
- the operators T_b and Z_b of its (3), and the system (4);
- the rule (17) and (18), with the products of lower orders named and not written;
- the heat exterior E = c X^(-A) H(2d/X), as the solution of T_{-(A+1/2)} F - 2 (X F)_XX = 0;
- the stresses tau_theta = X^-1 int x R_theta and tau_z = (2X)^(-1/2) int R_z;
- the exterior pressure -int F_ext^2.

Its code (gitlab.umiacs.umd.edu/ramanid/swirl-collapse, `axis_cone.py`) holds the family and the matching route:
- F_0 and U_0 Chebyshev sums in eta;
- the annulus content, a bump in X times a tensor Chebyshev sum;
- the six functions from the stress T_0 of OpenAI 2026, eqs. (4.11) and (4.15)-(4.16);
- the five cumulative integrals M, I, J, S and Pi that build them.

Check (`core_rule`): the system of 2 is the paper's (3) and (4) term for term. The paper's (17) and (18) as printed
hold -(A + 1/2) F_k and -A U_k inside L^-1, where its own (3) gives +(A + 1/2) and +A. They differ from (3) and (4) at
order k by exactly 2 (A + 1/2) L^-1 F_k and 2 A L^-1 U_k. The rule of 2 is what (3) and (4) give. With
H(Z) = Z^(-1-h) U(1 + h, 2, 1/Z), the paper's exterior is F_ext of 3, and `matching_rule` checks that it solves the
equation the paper names.

Check (`matching_rule`): let M_X = U, I_X = 2 X F, J_X = 2 X F U, S_X = U^2 - X F^2 and Pi_X = F^2. Continuity,
integrated from the axis, is V = X v0 = L^-1 (2 eta X U - 2 D eta M - d M_eta). The code's stress is minus the
integrated residuals, for any F and U:
- (X T0_theta)_X = -X R_theta;
- (sqrt(2X) T0_z)_X = -R_z.

With one part of Q_s changed, it is not. The matching route of the code and the torque and force of 4 are one
identity. It holds for each member of the family, whatever its weights.

## 7. The walls of a medium

The core's angular speed is v = r tau^(-1-h) F(X, eta), with tau = T - t and X = r^2 / (2 nu tau), tau in
seconds. That is how Proposition 20 of the millennium chapter on the coupled system takes it. A medium leaves the
conditions of (1) at walls:
- its speed passes a share of its sound speed, or the light speed;
- its speed passes the speed at which one particle carries the energy that frees an electron;
- the radius at X falls to the spacing below which it is not a continuum;
- the time left falls to its relaxation time, where it answers as an elastic solid.

Check (`core_radius`): on [-1, 1], F at X is at least the data's c_0 - sum |c_m|, less two sums. They are the sum
of n_k (l^2 X)^k to the order that the norms reach, and B_f (l^2 X / r)^k past it. Each term comes from the proof on
one ellipse, and the bound rounds down to a multiple of 2^-bits. With tau <= 1, v^2 >= 2 nu X F_low^2 / tau. Each
wall is an exact time left by which the core passes it. The X of a proved radius where X F_low^2 is largest is 43/32 on E_(1.1), with F_low near 0.75.

| medium | first wall | its time left | speed of light | radius at the spacing |
|---|---|---|---|---|
| water | 3/10 of sound | 10^-12 to 10^-11 s | 10^-23 to 10^-22 s | 10^-14 to 10^-13 s |
| air | 3/10 of sound | 10^-9 to 10^-8 s | 10^-22 to 10^-21 s | 10^-10 to 10^-9 s |
| neutron star matter | 3/10 of sound | 10^-16 to 10^-15 s | 10^-17 to 10^-16 s | 10^-30 to 10^-29 s |

In water, four walls fall within two decades of each other: sound, the elastic answer, the spacing, and the
collisions that free an electron. The radius at X still halves 48 to 53 times before the Planck time. Neutron star
matter passes the light speed thirteen decades before its radius reaches its spacing.

The constants are the cfg's:
- water at 20 C by IAPWS R6-95 and R12-08;
- air at 20 C and 0.1 MPa from standard tables;
- the relaxation of each, as its order of magnitude;
- neutron star matter at nuclear density, with order estimates of its viscosity and sound speed.

The data are the cfg's, F_0 = 1, and not the matched datum of 5. The time of each wall scales as F_low^2.

## 8. The datum's tangent

The datum's right side G(Pi_0) = -int_0^(X_b) F_blend^2 dX - int_(X_b)^inf F_ext^2 dX holds the exterior. The
exterior is not analytic at eta = -1 and +1. F_ext is the second solution U of Kummer's equation at X / (2d), and
its expansion as d falls to 0 diverges.

Thus G leaves each space of functions analytic on an ellipse about [-1, 1]. The datum lives on a cut
|eta| <= a < 1, where the exterior is analytic. The rule is local in eta, with its integrals all in X, and the cut
problem closes.

Check (`core_radius` with `cfg/core_radius_cut.cfg`): write the rule in xi = eta / a, with:
- eta = a xi and d/deta = (1 / a) d/dxi;
- L = (1 - h a^2) - h a^2 T_2;
- d = (1 - a^2 / 2) - (a^2 / 2) T_2;
- d f_eta = (1 / a) [(1 - xi^2) f_xi + (1 - a^2) xi^2 f_xi].

At a = 1 it gives the record of 5 to the last bit. At a = 9/10, the proof carried to 100 on the device gives
X < 1.73 on E_(1.1), X < 1.88 on E_(5/4) and X < 1.77 on E_(3/2). That is below X_b = 2. The cut loses the exact form
of the feet, and the radius with it.

The datum enters the core through Z_{-2A} Pi alone, and each order takes one eta-derivative and pays
1 / (2 (k+1)^2) for it. Along a datum direction e^(mu eta), each order of the tangent is exactly e^(mu eta) times a
polynomial in mu. Only a path that takes the derivative of e^(mu eta) at each order reaches mu^k at order k.

Check (`core_tangent`): to order 20, du_k has degree k in mu, and df_k degree k from k = 2. With
sigma = D eta + U_0 d, their top weights are these products, each weight exact:
- du_1 = L d / 2;
- du_(k+1) = sigma L du_k / (2 (k+1)^2);
- dw_k = -L d du_k / (k + 1);
- df_(k+1) = (sigma L df_k + F_0 dw_k) / (2 (k+1)(k+2)).

At eta = 1/2 on the cut 9/10, sigma = 173/400, and the top coefficient of dF_k is below 0 at each order. The
coefficient of mu^k grows by a factor near sigma mu / (2 k^2) an order.

The sum of each path that takes one derivative a step is a system in X at a fixed eta. With Y = X / L^2, V' = dU and
the inflow W = -mu L d V / Y,
    2 (Y V'')' - mu s(Y) V' + mu L d U'(Y) V = mu L d,   2 (Y dF)'' = mu s(Y) dF + W (Y F)',
s(Y) = L (D eta + d U(Y, eta)), and a path that skips a derivative is smaller by mu^(-1/2). The growth of the tangent
is e^(sqrt(mu) Phi(Y)), with Phi(Y) = int_0^Y sqrt(s(y) / (2 y)) dy. At Y near 0 that is the Bessel series that the
top weights sum to. The function s holds the core's axial field along X, and the core holds the datum from U_1 on.
Thus the exponent of the growth is the datum's own.

The derivative of G on a direction of eta-frequency mu then grows as e^(c sqrt(mu)), and the datum sets c. The lemma
of the workbook, Kantorovich's, asks a bound on that derivative over a ball. No fixed space of functions in eta gives
it.

On [0, Y_1], let s_eff = s - L d Y max(U', 0). Where s_eff >= s_least > 0, y = V' and y' stay at least 0.
There V <= Y y, and 2 (Y y')' >= mu s_least y + mu L d. The function z = (L d / s_least) (I_0(sqrt(2 s_least mu Y))
- 1) solves it with equality. The difference y - z, 0 at Y = 0, stays at least 0. Where (Y F)' is past 0 as well, W <= 0 drives dF below 0, and -dF grows
as z does.

The point is the vertex eta_v = a (rho0 + 1 / rho0) / 2 of the ellipse. The Chebyshev weights of e^(mu eta) in xi are
2 I_m(mu a), all past 0, and its norm on E_rho0 is e^(mu eta_v). The norm of a field is at least its value at the
vertex, since |T_m(xi_v)| <= rho0^m there. Take the ratio of the derivative of G on e^(mu eta) to the own norm of
e^(mu eta). It is then at least the growth of the tangent at the vertex. A point inside the cut would set e^(mu eta)
against e^(mu eta_v), and lose.

Check (`core_radius` with the cut's `principal`): take the vertex of each ellipse, on Y in [0, 1.25] cut in 64
pieces. Read the core's U, U' and (Y F)' from three sources. They are the exact orders to 24, the device's magnitudes on
E_rho0 to 100, and the reached proof's tail past it. With each bound exact, they give:

| ellipse | vertex eta_v | s_eff at least | (Y F)' at least |
|---|---|---|---|
| E_(1.1) | 0.9041 | 0.3941 | 0.9951 |
| E_(5/4) | 0.9225 | 0.4085 | 0.9951 |
| E_(3/2) | 0.9750 | 0.4550 | 0.9951 |

Check (`lean/CoreRadius/Principal.lean`):
- `principal_comparison` puts y above theta z for theta in [0, 1), by a continuous induction on p - theta p_z.
- `principal_lower` takes theta to 1.
- `principal_growth` puts y above (c / s0) sum_(k=1..K) (s0 mu Y / 2)^k / (k!)^2 for each K. Those are the partial
  sums of (c / s0) (I_0(sqrt(2 s0 mu Y)) - 1), each a polynomial that solves the inequality.

The kernel checks it on the axioms propext, Classical.choice and Quot.sound alone.

Measured (`core_tangent` with `measure`): at the vertex of E_(1.1), to order 32, the base's s(Y) gives
Phi(Y) = sqrt(2 s_0 Y) sum e_k Y^k / (2k + 1) exactly. The run sums the principal and the full tangent exactly for
mu = 1, 4, 16 and 64 on Y = 1/8 to 1.

The principal axial field follows the measured Phi with the Bessel factor. At Y = 1,
ln|y| - sqrt(mu) Phi(Y) + ln(mu) / 4 is -3.35, -2.43, -1.99 and -1.90. From mu = 16 on, it is flat in Y to 0.01. The full tangent over the principal, less 1, is

| Y | mu = 4 | mu = 16 | mu = 64 |
|---|---|---|---|
| 1/4, axial | -2.75 | -0.80 | -0.30 |
| 1, axial | -3.51 | -1.28 | -0.58 |
| 1, swirl | -8.45 | -1.68 | -0.66 |

and times sqrt(mu) it falls toward a constant near -5 at Y = 1. The paths that skip a derivative are a part of
order mu^(-1/2) with a large constant. Below mu = 16 they outweigh the principal part, and turn its sign.

Taken apart (`core_tangent` with `apart`): the tangent with mu fixed, and each part that the principal system
leaves out switched on alone. The parts are the slope P_eta of d/deta (e^(mu eta) P), and the plain terms that take
no derivative. Also the pressure dp_k past k = 0. The run is at the same vertex to order 28. With every part off the weights read at the vertex are the principal
system's at every order, exactly. At Y = 1, each part's share of the principal axial field is

| part | mu = 4 | mu = 16 | mu = 64 |
|---|---|---|---|
| slope | -0.64 | -0.59 | -0.46 |
| plain | -2.63 | -0.60 | -0.07 |
| pressure | -0.0004 | -0.005 | -0.027 |
| the parts together, less their sum | -0.24 | -0.09 | -0.02 |

The plain terms fall as mu^(-1) or faster, and the pressure stays a few in a hundred. The slope falls slowest. It
grows along Y: -0.15 at Y = 1/4 and -0.46 at Y = 1 for mu = 64. At mu = 64 it is the majority of the rest, of the
axial field and of the swirl. The phase varies along eta with s(Y, eta), and d/deta of e^(mu eta + sqrt(mu) Phi) brings
mu + sqrt(mu) Phi_eta.

The slope at larger mu (`core_tangent` with `slope`): the principal part and the slope switched on alone, at the
same vertex to order 44. The run takes mu = 128, 256 and 512 on Y = 1/8, 1/4 and 1/2. It writes the last order's term
against the sum for each, at max 10^-26 of it. The slope's share of the principal is

| Y | axial, mu = 128 | mu = 256 | mu = 512 | swirl, mu = 128 | mu = 256 | mu = 512 |
|---|---|---|---|---|---|---|
| 1/8 | -0.073 | -0.067 | -0.058 | -0.152 | -0.110 | -0.085 |
| 1/4 | -0.134 | -0.116 | -0.096 | -0.216 | -0.167 | -0.133 |
| 1/2 | -0.232 | -0.192 | -0.154 | -0.323 | -0.257 | -0.204 |

and at one Y it falls by a tenth to a quarter as mu doubles. The principal part is near a function of mu Y alone: the
axial field to within 1 in 200, and the swirl to within 4 in 100. So is e^(sqrt(mu) Phi(Y)) with Phi near
sqrt(2 s_0 Y). The slope's share is near h(mu Y) / mu: mu times the axial share is

| mu Y | 16 | 32 | 64 | 128 | 256 |
|---|---|---|---|---|---|
| mu times the axial share | -9.4 | -17.2 | -29.8 | -49.2 | -79.0 |

the same to within 2 in 100 for each mu from 16 to 512 that reaches it. The product of mu and the swirl share nears its own h as
mu grows. Its step at mu Y = 64 is near half as large each time mu doubles. The function h grows more slowly than mu Y, and at one
Y the slope's share falls as mu grows.

The phase in both directions (`core_tangent` with `phase`): the slope turns mu into mu + d/deta at Y fixed. The
growth e^(sqrt(mu) Psi(Y, eta)) asks 2 Y mu Psi_Y^2 = s (mu + sqrt(mu) Psi_eta). Then Psi = Phi + Phi_1 / sqrt(mu) +
..., where Phi_1 = (1/2) int_0^Y Phi' Phi_eta dY is a series in Y with exact coefficients. The slope's share nears
e^(Phi_1) - 1 as mu grows. The slope leaves the exponent sqrt(mu) Phi as it is and sets the growth's amplitude by
e^(Phi_1). At the vertex of E_(1.1), to order 44, Phi_1 = -0.0628 Y - 0.0135 Y^2 + 0.0127 Y^3 + ..., its first
coefficient s_eta / 4 at Y = 0, and

| Y | 1/8 | 1/4 | 1/2 | 1 |
|---|---|---|---|---|
| e^(Phi_1) - 1 | -0.008 | -0.016 | -0.033 | -0.060 |

Check (`core_tangent` with `phase`): the root squared is s / s_0 and the root times the quotient is s_eta at every order
to 44.

The slope's share at mu = 512 is seven times e^(Phi_1) - 1 at Y = 1/8, and five times at Y = 1/2. The rest is the
part of order mu^(-1/2). At Y = 1/2, sqrt(mu) times the axial share less e^(Phi_1) - 1 is -1.89, -2.26, -2.55 and
-2.76 for mu = 64, 128, 256 and 512. Its steps fall, and the swirl's did not settle by mu = 512.

The amplitude past Phi_1 (`core_tangent` with `phase`): let y = e^(sqrt(mu) Phi) (A_0 + A_1 / sqrt(mu) + ...).
The terms of order 1 / mu give A_1. The slope's part of A_1 / A_0 less the principal's is
D(Y) = sqrt(Y / (2 s_0)) sum d_n Y^n, a series with exact coefficients. The inflow's terms cancel between the two.

A_0 starts from the Bessel solution (L d / s_0) (I_0(sqrt(2 s_0 mu Y)) - 1) near Y = 0. Its size there is
(L d / s_0) (2 pi)^(-1/2) (2 s_0 mu Y)^(-1/4). Its eta-derivative carries d_eta / d = -2 eta / (1 - eta^2), near -9.9
at the vertex, where d is near 0.18. The first coefficient d_0 = s_0 (L_eta / L + d_eta / d) - (3/2) s_eta is
-4.76, and the rest of the series is small. The slope's share is e^(Phi_1) (1 + D / sqrt(mu)) - 1 to order
mu^(-1/2), and C(Y) = e^(Phi_1) D(Y) is

| Y | 1/8 | 1/4 | 1/2 | 1 |
|---|---|---|---|---|
| C(Y) | -1.645 | -2.312 | -3.233 | -4.512 |

Check (`core_tangent` with `phase`): d_0 is s_0 (L_eta / L + d_eta / d) - (3/2) s_eta at Y = 0, taken by hand.

Take sqrt(mu) times the axial share less e^(Phi_1) - 1 as C + b / sqrt(mu), through mu = 256 and 512. It gives
C = -2.313 at Y = 1/4 and -3.247 at Y = 1/2. At Y = 1/8, where mu Y is smallest, it gives -1.596.

The swirl's amplitude past Phi_1 (`core_tangent` with `phase`): let
g = e^(sqrt(mu) Phi) A_0 (b_0 + b_1 / sqrt(mu) + ...). With N = L d U' and F = L d (Y f)' / Y, b_0 solves
4 Y Phi' b_0' + (2 Phi' - N / Phi') b_0 = -F / Phi'. It is the same with the slope on and off. The swirl's share
nears e^(Phi_1) - 1 as the axial's does.

Four things drive b_1, slope on less off:
- the growth of e^(Phi_1);
- the eta-derivative of A_0 b_0;
- the axial D, through the inflow;
- P.

The swirl's share is e^(Phi_1) (1 + C / sqrt(mu)) - 1, with C(Y) = e^(Phi_1) sqrt(Y / (2 s_0)) sum c_n Y^n and each
c_n exact. The first coefficient c_0 = (3/2) s_0 (L_eta / L + d_eta / d) + (1/2) s_0 f_eta / f_0 - 2 s_eta is -7.20, and the rest of the
series is small:

| Y | 1/8 | 1/4 | 1/2 | 1 |
|---|---|---|---|---|
| C(Y), the swirl | -2.485 | -3.484 | -4.834 | -6.553 |

Check (`core_tangent` with `phase`): b_0 is -L d f_0 / s_0 and c_0 the value above at Y = 0, taken by hand.

Take the swirl's sqrt(mu) times its share less e^(Phi_1) - 1. Its steps do not fall by 1/sqrt(2) as mu doubles,
because its part of order 1 / mu is large. Taken as C + b / sqrt(mu) + c / mu through mu = 128, 256 and 512, the swirl
gives C = -3.506 at Y = 1/4 and -4.868 at Y = 1/2. At Y = 1/8 it gives -2.362, with c near -100 to -130. The axial,
taken the same way, gives -2.381 and -3.250.

What remains to prove it:
- lower bounds on the system in X, with error bounds of Olver's type, on the base fields' bounds, for the paths that
  skip a derivative;
- the amplitude's eta-derivatives, by Cauchy's estimates on disks of radius near mu^(-1/2);
- the integral of G against the blend near X_b.

## Order

0, then 1, then 2, then 3, then 4, then 5 and 6, then 7, then 8.
