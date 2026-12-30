# QFE-Stage4-Beyond

**一次相転移クオリアフェリー方程式（QFE）Stage IV 拡張解析・監査・可視化リポジトリ**  
*Beyond Stage III: Multi-DOF $K$-Fiber Manifold, Non-Gaussian Lévy / Jump-Diffusion Noise, and Coupled $N$-Node Network QFE*

> **Scope & Epistemic Boundary (Two-Ledger Governance / Claim Firewall)**  
> 本リポジトリの全数理解析・事前登録ゲート監査・確率微分方程式（SDE）シミュレーションは、**三人称の操作論的・情報理論的階層（L0–L3）**に厳密に閉じている。検証された動的現象はすべて `EXISTING_THEORY_SUFFICIENT`（確率分岐、Eyring–Kramers 脱出理論、遅速系の断熱消去、有界スコア Esscher ティルティング、Lévy $\alpha$-安定積分、スペクトル・グラフ理論）へ還元される。現象的同一性（$Q_A = Q_B$）や主観転送・存在論的実体（L5–L6）の推論は行わない：`FCF(Claim_{L5–L6}) = SILENT_ABORT: ⊥`。

---

## アーキテクチャ全体像（Stage I–III → Stage IV）

```mermaid
flowchart LR
  S1["Stage I (Paper)<br/>2–4–6 Landau<br/>Dual No-Go Theorems"] --> S2["Stage II (Paper / S0)<br/>Plan B-Snowball (2D)<br/>θ_u=0, g=4, τ_u=45"]
  S2 --> S3["Stage III (Paper / S0)<br/>2-DOF Orthogonal Fiber<br/>r_⊥(m²), ε_crit^QF12=0.01523"]
  S3 --> S4A["Stage IV-A<br/>Multi-DOF K-Fiber<br/>K∈{1,2,4,8}, λ_comp, L₂ Dilution"]
  S3 --> S4B["Stage IV-B<br/>Non-Gaussian Noise<br/>Lévy α-stable & Jump-Diffusion"]
  S3 --> S4C["Stage IV-C<br/>Coupled N-Node Network<br/>K₈ / C₈ / 2×K₄, J_⊥ Fiber Sync"]
```

![Stage I-III to Stage IV Architecture & Gate Audit Summary](figures/fig0_stage4_architecture.png)

---

## 参照ベースライン（Stage 0 回帰検証）

凍結パラメータ（[paper_reference/STAGE1_3_SUMMARY.md](paper_reference/STAGE1_3_SUMMARY.md)）:
- $V_0(m;r) = -\frac{r}{2}m^2 - \frac{a}{4}m^4 + \frac{b}{6}m^6$（$a=2.00,\; b=1.00$）
- $r_{\mathrm{eff}}(\Gamma) = r_0 + \kappa_r \Theta(\Gamma-\Gamma_c)(1 - e^{-(\Gamma-\Gamma_c)/\Delta\Gamma})$（$r_0=-0.85,\; \kappa_r=1.00,\; \Gamma_c=1.00,\; \Delta\Gamma=0.15$）
- 点火点 $\Gamma_{\mathrm{ignite}}=2.0 \implies r_{\mathrm{ignite}}=+0.1487274,\; m_{\mathrm{ig}}^*=1.4402$／切断後ラッチ $m_{\mathrm{sv}}^*=1.1811$
- $N_{\mathrm{node}}=8,\; D_{\mathrm{diff}}=0.010,\; h=0.0200\;(\tilde{h}=0.02/\sqrt{8}=0.007071),\; g=4.00,\; \tau_u=45.0,\; M_{\mathrm{box}}=M_\perp=1.50$
- 直交ファイバー: $r_{\perp,0}=-0.50,\; c_\perp=0.70,\; a_\perp=1.00,\; D_\perp=0.050,\; \varepsilon_{\mathrm{leak,crit}}^{\mathrm{QF12}}=0.01523$

Stage 0 再現結果（純 C / OpenMP、`dt=0.01`、`seed_base=2026123000`）:
- `SNOWBALL_GRAIN`: **197/200 (98.5%, 95% Wilson CI [95.7%, 99.5%])**
- `SNOWBALL_NULL`: **96/200 (48.0%, $p=0.6207$)**
- `NO_LOOP_PLAN_B`: **121/200 (60.5%)** / `EQUILIBRIUM_NOISE` ($\theta_u=1$): **96/200 (48.0%)**
- Stage III 2-DOF Fiber: $\varepsilon=0$ で $\widehat{H}_{\mathrm{MM}}=0.6905$ (95% UCL `0.6975` $\ge \ln 2$)、$\varepsilon=0.12$ で $\widehat{H}_{\mathrm{MM}}=0.1042$、ラッチ生存 `198/200 (99.0%)`
- 数値コア検証: Gil–Pelaez Simpson 誤差 `5.743e-08`、FP 1D $\varepsilon=0$ 誤差 `0.000e+00`、`NaN/Inf = 0`

---

## Stage IV-A: 多自由度 $K$-Fiber 直交多様体

$$\dot{q}_i = (r_{\perp,0} + c_\perp m^2) q_i - a_\perp q_i^3 - \lambda_{\mathrm{comp}}\Bigl(\sum_{j\neq i} q_j^2\Bigr) q_i + \varepsilon_{\mathrm{leak},i} m + \sqrt{2 D_\perp}\,\xi_{\perp,i}(t), \qquad i = 1,\dots,K$$

単一ファイバー反転障壁（$\lambda_{\mathrm{comp}} < a_\perp$ のとき超立方体角井戸 $\pm q^*$ が安定）:
$$\Delta V_{\mathrm{flip}}(K, \lambda_{\mathrm{comp}}) = \frac{r_\perp^2 (a_\perp - \lambda_{\mathrm{comp}})}{4\,[a_\perp + (K-1)\lambda_{\mathrm{comp}}]\,[a_\perp + (K-2)\lambda_{\mathrm{comp}}]}$$

![Stage IV-A Multi-DOF K-Fiber Manifold](figures/fig1_stage4a_multidof.png)

### 主な発見（L0–L3）
1. **Joint $2^K$ Miller–Madow の呪い（`Gate_IVA.2 PASS`）**: $K=8$（$2^8=256$ 状態、$n=200$）では観測ユニーク状態数が `139/256` に留まり、同時 plug-in 条件付きエントロピーが **`3.7846`（理論値 $8\ln 2 = 5.5452$ の 68.3%）** へ崩壊。一方、周辺和 $\sum_i \widehat{H}_{\mathrm{MM}}(Q_i\mid\Omega)$ は **`5.5611`（100.3%）** を維持（最大ペア相互情報量 `0.0162` nats）。
2. **単純ブートストラップの2次下方バイアス（`Gate_IVA.1 LINEAGE FAIL`）**: 周辺和点推定値は $K=8$ で `5.5611 >= 5.5452` かつマクロ選択率 $\ge 97.0\%$ だが、Miller–Madow 推定量の復元抽出ブートストラップ自体が2次曲率バイアス $-KB/(2n)$ を持ち込み、95% UCL が `5.5280` へわずかに低下した。
3. **Hypercubic → WTA 転移と有限温度 PR フロア（`Gate_IVA.3 LINEAGE FAIL`）**: $\lambda_{\mathrm{comp}}$ を `0.00 → 2.00` に増やすと活性ファイバー数は `3.93 → 1.57`、Participation Ratio は `3.613 → 1.808`（$K=2$ では `1.85 → 1.47 → 1.27`）へ低下。ただし $D_\perp=0.050$ が非活性 $K-1$ 方向に熱揺らぎ（rms $\approx 0.23$）を与えるため、ゼロ温極限の $\mathrm{PR}=1.0$ には到達せず有限温度フロアが残る。
4. **$L_2$ 漏洩希釈優位（`Gate_IVA.4 PASS`）**: $K=4, \varepsilon_{\mathrm{tot}}=0.030$ において、均一漏洩（$\varepsilon_i=\varepsilon_{\mathrm{tot}}$：`1.7545` nats）に対し $L_2$ 分散（$\varepsilon_i=\varepsilon_{\mathrm{tot}}/\sqrt{4}$：**`2.5128` nats**）は **+0.7583 nats** の水深を温存。

---

## Stage IV-B: 非ガウスノイズ（Lévy $\alpha$-安定飛行・ジャンプ拡散）

線形断熱極限での対称 Lévy $\alpha$-安定ノイズ（$\gamma_\alpha = \sqrt{D_{\mathrm{diff}}}$）下における選択率の閉形式理論:
$$P_{\mathrm{lin}}(\alpha) = F_{S_\alpha}(z_\alpha), \qquad z_\alpha = \frac{\tilde{h}}{\gamma_\alpha}\,\alpha^{1/\alpha}\,r_{\mathrm{ignite}}^{1/\alpha - 1}\,\bigl[(g - r_{\mathrm{ignite}})\tau_u\bigr]^{1 - 1/\alpha}$$

![Stage IV-B Non-Gaussian Noise Results](figures/fig2_stage4b_nongaussian.png)

### 主な発見（L0–L3）
1. **ボックス制限 Lévy 緩和（`Gate_IVB.1–2 PASS`）**: 対称 Null（$h=0$）は全 $\alpha\in\{2.0, 1.6, 1.2\}$ で偏りなし（$p \in [0.179, 0.621]$）。$\alpha$ が `2.0 → 1.2` へ下がると選択率は `98.4% → 77.6%`（$-20.8$ pp、線形理論 RMSE `0.1031`）へ低下するが、生存圏クランプ $|m|\le 1.50$ が極端な重裾ジャンプを切り詰めるため、$\alpha=1.2$ では無制限線形理論（`57.9%`）を **+19.7 pp 上回る緩和効果**を示す。
2. **分散一致ジャンプ拡散のラッチ破断と遅い記憶の自己修復（`Gate_IVB.3 PASS`）**: $D_{\mathrm{tot}}\equiv 0.010, \eta_J=0.50$ でジャンプ頻度 $\lambda_J$ を `50 → 0.02`（$\sigma_J: 0.014 \to 0.707$）へ下げると、点火選択率は CLT 効果で **`98.0%–99.6%`** を維持する一方、切断後ラッチ無脱出生存率（$T=2000$ 中に一度も $m<0.5$ へ落ちない割合）は **`100.0% → 0.4%`（平均初脱出時間 `2000.0 → 275.3`）** へ急落。注目すべきことに、終端 $t=2000$ 時点の正枝復帰率（`end_ok`）は遅い記憶状態 $u(t)\approx m_{\mathrm{sv}}^*$ の引き戻しにより **`100.0%`** を維持した。
3. **非ガウス直交ファイバーの反ガラス箱効果（`Gate_IVB.4 LINEAGE FAIL`）**: $\alpha=1.6$ の直交ファイバーは $\varepsilon_{\mathrm{leak}}=0$ で $\ln 2$ 水深を保持（95% UCL `0.7008`）したが、強漏洩 $\varepsilon_{\mathrm{leak}}=0.120$ でも **`H_MM = 0.5340`**（ガウス FP 理論 `0.0140`、ゲート閾値 `< 0.35`）に留まり、重裾ジャンプによる双方向障壁越えが漏洩崩壊を阻害した。

---

## Stage IV-C: 結合 $N$-Node ネットワーク QFE

正規化グラフラプラシアン $\tilde{L} = (D - W)/\bar{d}$（最小正固有値 = Fiedler 値 $\lambda_2$）による結合 Snowball ネットワーク:
$$\dot{m}_i = (r_{\mathrm{ig}} - g)m_i + a m_i^3 - b m_i^5 + \tilde{h}_i + g u_i - J(\tilde{L} m)_i + \sqrt{2 D_{\mathrm{diff}}}\,\xi_{m,i}(t)$$

トポロジー別 Fiedler 値と線形臨界結合 $J_c = r_{\mathrm{ig}} / \lambda_2$:
- **Complete $K_8$**: $\lambda_2 = 1.1429,\; J_c = 0.1301$
- **Ring $C_8$**: $\lambda_2 = 0.2929,\; J_c = 0.5078$
- **Modular $2\times K_4$（架橋重み $w_b=0.2$）**: $\lambda_2 = 0.0304,\; J_c = 4.8845$

![Stage IV-C Coupled N-Node Network QFE](figures/fig3_stage4c_network.png)

### 主な発見（L0–L3）
1. **Sub-Fiedler バイアス同期（`Gate_IVC.1 LINEAGE FAIL`）**: 非結合（$J=0$）では 3 トポロジーともキメラ分裂 `6.2%–8.8%`（全員一致+ `88.1%–90.6%`）を生じるが、正の Snowball バイアス $\tilde{h}=0.00707$ 下では極弱結合 **`J=0.05`**（線形 $J_c$ を大幅に下回る領域）でさえ $K_8, C_8, 2\times K_4$ のすべてが **`100.0%` 全員一致同期（キメラ `0.0%`）** に達した。架橋ドリフト $J(w_b/\bar{d})m_A \approx 0.0046$ が $\tilde{h}$ と同オーダーとなり、分岐前に少数の負枝逸脱を消去するためである。
2. **集団 $\sqrt{N}$ 増幅と $\theta_u$ ループノイズ耐性（`Gate_IVC.2 PASS`）**: $\tau_u=8.0$, 固定 $\tilde{h}_i=0.02/\sqrt{8}$ で $N=1 \to 4 \to 8 \to 16$ にすると選択率は **`82.0% → 97.0% → 99.5% → 100.0%`**（理論 $\Phi(\sqrt{N}z_0)$ と精密一致）。また $\tau_u=45.0, \theta_u=0.05$ で $N=1$ は `77.0%` へ落ちるが $K_8$ は **`98.5%`** を維持。
3. **直交ファイバー同期エントロピー圧縮（`Gate_IVC.3 PASS`）**: $K_8$ のファイバー結合 $J_\perp$ を `0.00 → 1.20` に増やすと、単一ノード周辺水深 $\bar{H}_1 \approx 0.696$（$\ln 2$）は保たれたまま、平均ペア MI が **`0.0012 → 0.6898`** へ急上昇し、共分散固有値から推定した実効独立自由度 $K_{\mathrm{eff}}$ が **`7.722 → 1.000`**（$8\ln 2 \to \ln 2$）へ圧縮。
4. **敵対的少数ノード反転耐性（`Gate_IVC.4 PASS`）**: $J=0.80$ において、$k_{\mathrm{adv}}=2/8$ 反転まで $K_8$・$C_8$ とも **`100.0%`** 全員一致正枝を維持（$k_{\mathrm{adv}}=3/8$ でも $K_8$ `85.6%`, $C_8$ `91.9%`、キメラ `0.0%`）。

---

## 事前登録ゲート監査一覧（閾値緩和ゼロ / `prior_audit_lineage`）

完全な監査ログと SHA-256 マニフェストは [results/audit_lineage.json](results/audit_lineage.json) および [results/MANIFEST.sha256](results/MANIFEST.sha256) に保存されている（合計 **15/19 PASS**、4 件の誠実な系譜ノート）。

| Stage | Gate | Verdict | Metric | 評価項目 |
|---|---|---|---|---|
| Stage 0 | `Gate_0.0` | **PASS** | `max_simpson_err=5.74e-08, fp_err=0.00e+00, nans=0` | Numerical core & zero NaN |
| Stage 0 | `Gate_0.1` | **PASS** | `197/200 (98.5%, LCB 95.7%)` | Stage II `SNOWBALL_GRAIN` LCB >= 95% |
| Stage 0 | `Gate_0.2` | **PASS** | `null=48.0%(p=0.621), noloop=60.5%, eq=48.0%` | Stage II controls (null p>0.05, no-loop/eq <70%) |
| Stage 0 | `Gate_0.3` | **PASS** | `ucl0=0.6975, h12=0.1042, latch=198/200` | Stage III depth, collapse & latch >= 95% |
| Stage IV-A | `Gate_IVA.0` | **PASS** | `nans=0` | Zero NaN/Inf across all K-fiber runs |
| Stage IV-A | `Gate_IVA.1` | LINEAGE FAIL | `K=8 UCL=5.5280 (th=5.5452), min_rate=97.0%` | Extensive depth UCL >= K·ln2 (bootstrap −KB/2n bias) |
| Stage IV-A | `Gate_IVA.2` | **PASS** | `joint=68.3%, marg=100.3%` | Joint $2^8$ MM curse (<75%) vs marginal MM (>=95%) |
| Stage IV-A | `Gate_IVA.3` | LINEAGE FAIL | `PR(0)=3.613 -> PR(2.0)=1.808` | Hypercubic-to-WTA (PR<1.6; finite-$D_\perp$ floor) |
| Stage IV-A | `Gate_IVA.4` | **PASS** | `L2=2.5128 vs unif=1.7545 (diff=+0.7583)` | $L_2$ leakage dilution gain > 0.4 nats |
| Stage IV-B | `Gate_IVB.0` | **PASS** | `nans=0` | Zero NaN/Inf across all non-Gaussian runs |
| Stage IV-B | `Gate_IVB.1` | **PASS** | `all_null_ok=true` | Symmetric Lévy nulls unbiased (p>0.01) |
| Stage IV-B | `Gate_IVB.2` | **PASS** | `P(2.0)-P(1.2)=20.8pp, RMSE=0.1031` | Lévy degradation >=8pp & RMSE < 0.12 |
| Stage IV-B | `Gate_IVB.3` | **PASS** | `Gauss=100.0% vs rare=0.4%, min_ig=98.0%` | Jump-diff latch fracture >=15pp & ignition >=85% |
| Stage IV-B | `Gate_IVB.4` | LINEAGE FAIL | `UCL0=0.7008, HMM(0.12)=0.5340` | Lévy fiber leak collapse <0.35 (anti-glass-box) |
| Stage IV-C | `Gate_IVC.0` | **PASS** | `nans=0` | Zero NaN/Inf across all network runs |
| Stage IV-C | `Gate_IVC.1` | LINEAGE FAIL | `K8=100.0%, 2xK4=100.0%, chim=0.0%` | Fiedler gap at J=0.50 (sub-Fiedler bias-assisted sync) |
| Stage IV-C | `Gate_IVC.2` | **PASS** | `N=1: 82.0% -> N=16: 100.0%` | Collective $\sqrt{N}$ gain >=10pp & N=16 >=95% |
| Stage IV-C | `Gate_IVC.3` | **PASS** | `K_eff 7.72 -> 1.00, MI=0.690` | Fiber-sync compression ($K_{\mathrm{eff}}: >6 \to <2.5$) |
| Stage IV-C | `Gate_IVC.4` | **PASS** | `K8=100.0% vs C8=100.0%` | Adversarial minority ($k=2$: K8>=85% & >=C8) |

---

## インタラクティブ可視化（GitHub Pages 対応）

外部 CDN ゼロの自己完結型ダッシュボード [docs/index.html](docs/index.html) に全データ・SVG プロット・リアルタイム計算機（$\Delta V_{\mathrm{flip}}$ / Gil–Pelaez $F_{S_\alpha}(z_\alpha)$ / Fiedler $J_c$）を同梱しています。`main` ブランチへマージ後、リポジトリの **Settings → Pages → Branch: `main` / `/docs`** でそのまま公開できます。

## 再現手順（ゼロ外部依存: `gcc` + Python 3.12 標準ライブラリ）

```bash
# 1. C/OpenMP シミュレーションのビルドと実行（Stage 0 → IV-A → IV-B → IV-C）
make -C src all

# 2. 監査系譜・SHA-256 マニフェスト生成と検証
python3 scripts/verify_audit.py
sha256sum -c results/MANIFEST.sha256

# 3. 出版品質 SVG/PNG 図表の生成（PNG ラスタライズは Playwright Chromium を使用）
python3 scripts/generate_figures.py

# 4. ゼロ CDN インタラクティブダッシュボード生成
python3 scripts/build_dashboard.py
```

## リポジトリ構成

- `paper_reference/STAGE1_3_SUMMARY.md` — 論文 Stage I–III の凍結数式・ベンチマーク要約（生 PDF は非同梱）
- `src/` — 純 C11/OpenMP 高速 SDE エンジン（`qfe_core.h`, `stage0_baseline_check.c`, `stage4a_multi_dof.c`, `stage4b_nongaussian.c`, `stage4c_network.c`, `Makefile`）
- `results/` — 全実験 JSON 結果、`audit_lineage.json`、`MANIFEST.sha256`
- `scripts/` — `verify_audit.py`, `generate_figures.py`, `build_dashboard.py`
- `figures/` — `fig0..fig3.{svg,png}`
- `docs/index.html` — GitHub Pages 用インタラクティブ可視化ダッシュボード
