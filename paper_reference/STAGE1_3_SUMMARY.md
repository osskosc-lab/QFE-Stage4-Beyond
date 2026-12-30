# Frozen Stage I–III Benchmark Reference Summary (L0–L3)

Extracted from: *First-Order Phase-Transition Extension of the Qualia Ferry Equation: Dual No-Go Theorems, Non-Equilibrium Snowball Amplification, and Orthogonal-Fiber Water-Depth Preservation* (Keiichi Sato, December 25, 2026).

> **Scope & Epistemic Boundary (Two-Ledger / Claim Firewall):** All derivations, bounds, and stochastic simulations remain strictly within the third-person operational and information-theoretic strata (L0–L3). Every corroborated dynamical result is paired with `EXISTING_THEORY_SUFFICIENT`. No deduction of phenomenal identity ($Q_A = Q_B$), subjective transfer, or ontological substance (L5–L6) is licensed (`FCF(Claim_{L5–L6}) = SILENT_ABORT: ⊥`).

## 1. Bare 2–4–6 Landau Potential & Smooth Switch

$$V_0(m; r) = -\frac{r}{2} m^2 - \frac{a}{4} m^4 + \frac{b}{6} m^6, \qquad a = 2.00,\; b = 1.00$$

- Bistable interval: $-a^2/(4b) = -1.00 < r < 0$.
- Sub-Maxwell interval (unique basal minimum $m=0$): $-1.00 < r < r_{\mathrm{Max},0} = -3a^2/(16b) = -0.75$.
- Smooth environmental condensation switch:
  $$\Phi(\Gamma) = \Theta(\Gamma - \Gamma_c)\left(1 - e^{-(\Gamma - \Gamma_c)/\Delta\Gamma}\right), \qquad \Gamma_c = 1.00,\; \Delta\Gamma = 0.15$$
- Effective bifurcation parameter:
  $$r_{\mathrm{eff}}(\Gamma) = r_0 + \kappa_r \Phi(\Gamma), \qquad r_0 = -0.85,\; \kappa_r = 1.00$$

### Key Operating Regimes
- **Control ($\Gamma = 0$)**: $r_{\mathrm{eff}} = -0.85$, unique basal well $m^* \approx 0$.
- **Supercritical Ignition ($\Gamma_{\mathrm{ignite}} = 2.00$)**: $r_{\mathrm{ignite}} = -0.85 + (1 - e^{-1/0.15}) = +0.1487274$, positive stable branch $m_{\mathrm{ig}}^* = 1.4402$.
- **Post-Sever Metastable Latch ($\Gamma \to 0$)**: $r_{\mathrm{eff}} = r_0 = -0.85$, latched positive branch $m_{\mathrm{sv}}^* = 1.1811$.

## 2. Frozen Noise, Bias, and QF-12 Water-Depth Parameters

| Parameter | Value | Description |
|---|---|---|
| $N_{\mathrm{node}}$ | `8` | Reference node count |
| $D_{\mathrm{diff}}$ | `0.010` | Macro diffusion ($\sigma = \sqrt{2 D_{\mathrm{diff}}}$) |
| $h$ | `0.0200` | System bias ($\tilde{h} = h/\sqrt{N_{\mathrm{node}}} = 0.0070710678$) |
| $M_{\mathrm{box}}$ | `1.50` | Macro viability box $K = [-M_{\mathrm{box}}, M_{\mathrm{box}}]$ |
| $\beta_{\mathrm{in}}$ | `0.707107` | Input Esscher tilt ($\tilde{h}/D_{\mathrm{diff}} < \beta_{\mathrm{crit}} = 1.100630$) |
| $g$ | `4.00` | Snowball fast-mode confinement gain |
| $\tau_u$ | `45.0` | Slow feedback memory timescale |
| $\theta_u$ | `0.0` (NEQ) / `1.0` (EQ) | Loop noise ratio ($D_u / D_{\mathrm{eq}}$) |
| $T_{\mathrm{sim}}$ | `5360` | Post-washout integration horizon ($m(0)=u(0)=0$) |
| $\Lambda_{\mathrm{cool}}$ | `166.863` | $(g - r_{\mathrm{ignite}})^2 \tau_u / g$ |
| $z_0$ | `2.4138` | $\tilde{h}\sqrt{(g - r_{\mathrm{ignite}})\tau_u / (D_{\mathrm{diff}} r_{\mathrm{ignite}})}$ ($\Phi(z_0)=99.21\%$) |

## 3. Plan B-Snowball (Stage II) & 2-DOF Orthogonal Fiber (Stage III)

$$\begin{cases}
  \dot{m} = (r_{\mathrm{eff}}(\Gamma) - g) m + a m^3 - b m^5 + \tilde{h} + g u + \sqrt{2 D_{\mathrm{diff}}}\,\xi_m(t), \\
  \dot{u} = \dfrac{m - u}{\tau_u} + \sqrt{\dfrac{2 \theta_u D_{\mathrm{diff}}}{g \tau_u}}\,\xi_u(t), \\
  \dot{q}_\perp = (r_{\perp,0} + c_\perp m^2) q_\perp - a_\perp q_\perp^3 + \varepsilon_{\mathrm{leak}} m + \sqrt{2 D_\perp}\,\xi_\perp(t).
\end{cases}$$

- Frozen orthogonal fiber parameters: $r_{\perp,0} = -0.50$, $c_\perp = 0.70$, $a_\perp = 1.00$, $D_\perp = 0.050$, $M_\perp = 1.50$.
- QF-11/QF-12 lower bound for $Q_\perp = \mathbf{1}[q_\perp > 0]$:
  $$L_{\mathrm{QF12}}(\varepsilon_{\mathrm{leak}}) = \bigl(\ln 2 - 1.58052\,|\beta_\perp|\bigr)_+, \qquad \beta_\perp = \frac{\varepsilon_{\mathrm{leak}} m_{\mathrm{ig}}^*}{D_\perp}, \qquad \varepsilon_{\mathrm{leak,crit}}^{\mathrm{QF12}} = 0.01523.$$
- Stage II benchmark: `SNOWBALL_GRAIN` 99.5% (LCB 97.2%, pooled 98.41%); `SNOWBALL_NULL` 48.5%; `NO_LOOP_PLAN_B` 56.5%; `EQUILIBRIUM_NOISE` 54.5%.
- Stage III confirmatory benchmark (Run 3b): Miller–Madow 95% bootstrap UCL $= 0.7004 \ge \ln 2$ at $\varepsilon_{\mathrm{leak}} = 0$; glass-box collapse at $\varepsilon_{\mathrm{leak}} = 0.12$ ($\widehat{H}_{\mathrm{MM}} = 0.0667$).
