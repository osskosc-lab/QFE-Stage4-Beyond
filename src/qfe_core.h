#ifndef QFE_CORE_H
#define QFE_CORE_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif
#ifndef M_LN2
#define M_LN2 0.69314718055994530942
#endif

/* ---- Frozen Stage I-III Benchmark Parameters (L0-L3) ---- */
#define QFE_A            2.00
#define QFE_B            1.00
#define QFE_R0           (-0.85)
#define QFE_KAPPA_R      1.00
#define QFE_GAMMA_C      1.00
#define QFE_DELTA_GAMMA  0.15
#define QFE_N_NODE_REF   8
#define QFE_D_DIFF       0.010
#define QFE_H_SYS        0.0200
#define QFE_H_TILDE      (QFE_H_SYS / 2.8284271247461903) /* 0.02 / sqrt(8) */
#define QFE_M_BOX        1.50
#define QFE_G            4.00
#define QFE_TAU_U        45.0
#define QFE_R_PERP0      (-0.50)
#define QFE_C_PERP       0.70
#define QFE_A_PERP       1.00
#define QFE_D_PERP       0.050
#define QFE_M_PERP       1.50
#define QFE_M_IG_STAR    1.44021996
#define QFE_M_SV_STAR    1.18113163
#define QFE_BETA_CRIT    1.100630
#define QFE_QF12_SLOPE   1.58052328 /* C2/2 * osc_fib + ln2/4 * osc = (1/(2*sqrt(2))+ln2/4)*3.0 */
#define QFE_EPS_CRIT     0.01522911 /* ln2 * D_perp / (QFE_QF12_SLOPE * m_ig^*) */

static inline double qfe_phi_switch(double gamma) {
    if (gamma <= QFE_GAMMA_C) return 0.0;
    return 1.0 - exp(-(gamma - QFE_GAMMA_C) / QFE_DELTA_GAMMA);
}

static inline double qfe_r_eff(double gamma) {
    return QFE_R0 + QFE_KAPPA_R * qfe_phi_switch(gamma);
}

static inline double qfe_clamp(double x, double bound) {
    if (x > bound) return bound;
    if (x < -bound) return -bound;
    return x;
}

static inline double qfe_solve_m_star(double r) {
    /* Positive stable root of r*m + a*m^3 - b*m^5 = 0 => b*x^2 - a*x - r = 0, x = m^2 */
    double disc = QFE_A * QFE_A + 4.0 * QFE_B * r;
    if (disc <= 0.0) return 0.0;
    double x = (QFE_A + sqrt(disc)) / (2.0 * QFE_B);
    return x > 0.0 ? sqrt(x) : 0.0;
}

static inline double qfe_qf12_bound(double eps_leak, double m_star) {
    double beta_perp = fabs(eps_leak * m_star) / QFE_D_PERP;
    double val = M_LN2 - QFE_QF12_SLOPE * beta_perp;
    return val > 0.0 ? val : 0.0;
}

/* ---- Deterministic Per-Trajectory PRNG: splitmix64 -> xoshiro256++ ---- */
typedef struct {
    uint64_t s[4];
    int has_spare;
    double spare;
} rng_t;

static inline uint64_t splitmix64(uint64_t *x) {
    uint64_t z = (*x += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static inline uint64_t rotl64(const uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

static inline void rng_seed(rng_t *r, uint64_t seed, uint64_t stream_id, uint64_t traj_id) {
    uint64_t x = seed ^ (stream_id * 0x9e3779b97f4a7c15ULL) ^ (traj_id * 0xbf58476d1ce4e5b9ULL);
    r->s[0] = splitmix64(&x);
    r->s[1] = splitmix64(&x);
    r->s[2] = splitmix64(&x);
    r->s[3] = splitmix64(&x);
    r->has_spare = 0;
    r->spare = 0.0;
}

static inline uint64_t rng_next_u64(rng_t *r) {
    const uint64_t result = rotl64(r->s[0] + r->s[3], 23) + r->s[0];
    const uint64_t t = r->s[1] << 17;
    r->s[2] ^= r->s[0];
    r->s[3] ^= r->s[1];
    r->s[1] ^= r->s[2];
    r->s[0] ^= r->s[3];
    r->s[2] ^= t;
    r->s[3] = rotl64(r->s[3], 45);
    return result;
}

static inline double rng_uniform01(rng_t *r) {
    return (rng_next_u64(r) >> 11) * (1.0 / 9007199254740992.0);
}

static inline double rng_normal(rng_t *r) {
    if (r->has_spare) {
        r->has_spare = 0;
        return r->spare;
    }
    double u1 = rng_uniform01(r);
    double u2 = rng_uniform01(r);
    if (u1 < 1e-15) u1 = 1e-15;
    double mag = sqrt(-2.0 * log(u1));
    double ang = 2.0 * M_PI * u2;
    r->spare = mag * sin(ang);
    r->has_spare = 1;
    return mag * cos(ang);
}

static inline double rng_exp1(rng_t *r) {
    double u = rng_uniform01(r);
    if (u < 1e-15) u = 1e-15;
    return -log(u);
}

static inline int rng_poisson(rng_t *r, double lambda) {
    if (lambda <= 0.0) return 0;
    if (lambda < 30.0) {
        double L = exp(-lambda);
        double p = 1.0;
        int k = 0;
        do {
            k++;
            p *= rng_uniform01(r);
        } while (p > L);
        return k - 1;
    }
    /* Normal approximation fallback for very large lambda (never reached at dt=0.01, lam<=50) */
    double val = lambda + sqrt(lambda) * rng_normal(r);
    return val > 0.0 ? (int)llround(val) : 0;
}

/* Symmetric alpha-stable S_alpha(1, 0, 0) via Chambers-Mallows-Stuck.
 * Characteristic function: phi(t) = exp(-|t|^alpha).
 * For alpha = 2.0, S_2(1,0,0) = sqrt(2) * N(0,1). */
static inline double rng_stable(rng_t *r, double alpha) {
    if (alpha >= 2.0 - 1e-12) {
        return M_SQRT2 * rng_normal(r);
    }
    double U = M_PI * (rng_uniform01(r) - 0.5);
    const double lim = 0.5 * M_PI - 1e-12;
    if (U > lim) U = lim;
    if (U < -lim) U = -lim;
    double W = rng_exp1(r);
    if (W < 1e-15) W = 1e-15;
    double cosU = cos(U);
    if (cosU < 1e-15) cosU = 1e-15;
    double cos1aU = cos((1.0 - alpha) * U);
    if (cos1aU < 1e-15) cos1aU = 1e-15;
    double part1 = sin(alpha * U) / pow(cosU, 1.0 / alpha);
    double part2 = pow(cos1aU / W, (1.0 - alpha) / alpha);
    return part1 * part2;
}

/* Standard Normal CDF */
static inline double norm_cdf(double z) {
    return 0.5 * erfc(-z / M_SQRT2);
}

/* Exact Gil-Pelaez CDF for symmetric alpha-stable S_alpha(1, 0, 0):
 * F(z) = 1/2 + (1/pi) * int_0^{Tmax} [sin(t*z)/t] * exp(-t^alpha) dt
 * 4000-panel composite Simpson quadrature on [0, 30.0]. */
static inline double stable_cdf(double z, double alpha) {
    if (fabs(z) < 1e-15) return 0.5;
    if (alpha >= 2.0 - 1e-12) {
        return norm_cdf(z / M_SQRT2);
    }
    const int N = 4000; /* even */
    const double Tmax = 30.0;
    const double h = Tmax / (double)N;
    double sum = z; /* t=0 limit: sin(tz)/t * exp(0) = z */
    for (int i = 1; i < N; i++) {
        double t = i * h;
        double f = (sin(t * z) / t) * exp(-pow(t, alpha));
        sum += ((i & 1) ? 4.0 : 2.0) * f;
    }
    double f_end = (sin(Tmax * z) / Tmax) * exp(-pow(Tmax, alpha));
    sum += f_end;
    double val = 0.5 + (h / 3.0) * sum / M_PI;
    if (val < 0.0) val = 0.0;
    if (val > 1.0) val = 1.0;
    return val;
}

/* ---- Exact 1D Stationary Fokker-Planck Binary Entropy ----
 * Potential V(q) = -(r/2) q^2 + (a/4) q^4 - eps_m * q
 * Returns H(1[q > 0]) on [-M_perp, M_perp] with 2001-point trapezoidal mesh. */
static inline double fp_binary_entropy_1d(double r_perp, double a_perp, double eps_m, double D_perp, double M_perp) {
    const int N = 2001; /* odd => midpoint q=0 at index 1000 */
    const double dq = (2.0 * M_perp) / (double)(N - 1);
    double logp[2001];
    double max_lp = -1e300;
    for (int i = 0; i < N; i++) {
        double q = -M_perp + i * dq;
        double V = -0.5 * r_perp * q * q + 0.25 * a_perp * q * q * q * q - eps_m * q;
        double lp = -V / D_perp;
        logp[i] = lp;
        if (lp > max_lp) max_lp = lp;
    }
    double z_tot = 0.0, z_pos = 0.0;
    for (int i = 0; i < N; i++) {
        double w = (i == 0 || i == N - 1) ? 0.5 : 1.0;
        double p = w * exp(logp[i] - max_lp);
        z_tot += p;
        double q = -M_perp + i * dq;
        if (q > 0.0) z_pos += p;
        else if (q == 0.0) z_pos += 0.5 * p;
    }
    double pp = z_pos / z_tot;
    if (pp <= 1e-15 || pp >= 1.0 - 1e-15) return 0.0;
    return -pp * log(pp) - (1.0 - pp) * log(1.0 - pp);
}

/* ---- Statistical Utilities ---- */
static inline void wilson_ci95(int k, int n, double *lo, double *hi) {
    if (n <= 0) { *lo = 0.0; *hi = 0.0; return; }
    const double z = 1.959963984540054;
    const double z2 = z * z;
    double p = (double)k / (double)n;
    double denom = 1.0 + z2 / n;
    double center = (p + z2 / (2.0 * n)) / denom;
    double half = z * sqrt((p * (1.0 - p) + z2 / (4.0 * n)) / n) / denom;
    *lo = center - half;
    *hi = center + half;
    if (*lo < 0.0) *lo = 0.0;
    if (*hi > 1.0) *hi = 1.0;
}

static inline double binom_pvalue_two_sided(int k, int n) {
    if (n <= 0) return 1.0;
    double log_n_fact = lgamma((double)n + 1.0);
    double log_p_k = log_n_fact - lgamma((double)k + 1.0) - lgamma((double)(n - k) + 1.0) - n * M_LN2;
    double p_k = exp(log_p_k);
    double pval = 0.0;
    for (int j = 0; j <= n; j++) {
        double log_pj = log_n_fact - lgamma((double)j + 1.0) - lgamma((double)(n - j) + 1.0) - n * M_LN2;
        double pj = exp(log_pj);
        if (pj <= p_k + 1e-15) pval += pj;
    }
    return pval > 1.0 ? 1.0 : pval;
}

static inline int qfe_cmp_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

static inline int qfe_cmp_u32(const void *a, const void *b) {
    uint32_t ua = *(const uint32_t *)a;
    uint32_t ub = *(const uint32_t *)b;
    return (ua > ub) - (ua < ub);
}

typedef struct {
    double val;
    int idx;
} qfe_idx_val_t;

static inline int qfe_cmp_idx_val(const void *a, const void *b) {
    const qfe_idx_val_t *x = (const qfe_idx_val_t *)a;
    const qfe_idx_val_t *y = (const qfe_idx_val_t *)b;
    if (x->val < y->val) return -1;
    if (x->val > y->val) return 1;
    return x->idx - y->idx;
}

static inline void compute_quantile_bins(const double *omega, int n, int B, int *bins) {
    qfe_idx_val_t *arr = (qfe_idx_val_t *)malloc((size_t)n * sizeof(qfe_idx_val_t));
    for (int i = 0; i < n; i++) {
        arr[i].val = omega[i];
        arr[i].idx = i;
    }
    qsort(arr, (size_t)n, sizeof(qfe_idx_val_t), qfe_cmp_idx_val);
    for (int r = 0; r < n; r++) {
        int b = (r * B) / n;
        if (b >= B) b = B - 1;
        bins[arr[r].idx] = b;
    }
    free(arr);
}

static inline double binary_entropy_from_counts(int c1, int nb) {
    if (nb <= 0 || c1 <= 0 || c1 >= nb) return 0.0;
    double p1 = (double)c1 / (double)nb;
    double p0 = 1.0 - p1;
    return -p1 * log(p1) - p0 * log(p0);
}

static inline void cond_entropy_binary_mm(const int *q_bin, const int *bins, int n, int B,
                                          double *h_plug, double *h_mm) {
    int c1[32] = {0};
    int nb[32] = {0};
    for (int i = 0; i < n; i++) {
        int b = bins[i];
        nb[b]++;
        if (q_bin[i]) c1[b]++;
    }
    double hp = 0.0, hmm = 0.0;
    for (int b = 0; b < B; b++) {
        if (nb[b] > 0) {
            double hb = binary_entropy_from_counts(c1[b], nb[b]);
            double w = (double)nb[b] / (double)n;
            hp += w * hb;
            hmm += w * (hb + 1.0 / (2.0 * (double)nb[b]));
        }
    }
    *h_plug = hp;
    *h_mm = hmm;
}

static inline double marginal_entropy_binary(const int *q_bin, int n) {
    int c1 = 0;
    for (int i = 0; i < n; i++) if (q_bin[i]) c1++;
    return binary_entropy_from_counts(c1, n);
}

static inline void pairwise_mi_binary(const int *qa, const int *qb, int n,
                                      double *mi_plug, double *mi_mm) {
    int cnt[4] = {0, 0, 0, 0};
    int ca[2] = {0, 0}, cb[2] = {0, 0};
    for (int i = 0; i < n; i++) {
        int a = qa[i] ? 1 : 0;
        int b = qb[i] ? 1 : 0;
        cnt[a * 2 + b]++;
        ca[a]++;
        cb[b]++;
    }
    double mi = 0.0;
    for (int a = 0; a < 2; a++) {
        for (int b = 0; b < 2; b++) {
            int c = cnt[a * 2 + b];
            if (c > 0 && ca[a] > 0 && cb[b] > 0) {
                double pab = (double)c / n;
                double pa = (double)ca[a] / n;
                double pb = (double)cb[b] / n;
                mi += pab * log(pab / (pa * pb));
            }
        }
    }
    if (mi < 0.0) mi = 0.0;
    *mi_plug = mi;
    double bias = 1.0 / (2.0 * (double)n); /* (K_a - 1)(K_b - 1)/(2n) = 1/(2n) */
    *mi_mm = mi > bias ? (mi - bias) : 0.0;
}

static inline double qfe_sorted_percentile(const double *boots, int n_boot, double p) {
    double pos = p * (double)(n_boot - 1);
    int lo = (int)floor(pos);
    int hi = lo + 1;
    if (hi >= n_boot) hi = n_boot - 1;
    double frac = pos - (double)lo;
    return boots[lo] * (1.0 - frac) + boots[hi] * frac;
}

static inline void cond_entropy_binary_boot_mm(const int *q_bin, const int *bins, int n, int B,
                                               int n_boot, rng_t *rng,
                                               double *lo5, double *ucl95, double *lo25, double *hi975) {
    double *boots = (double *)malloc((size_t)n_boot * sizeof(double));
    for (int rep = 0; rep < n_boot; rep++) {
        int c1[32] = {0};
        int nb[32] = {0};
        for (int i = 0; i < n; i++) {
            int idx = (int)(rng_next_u64(rng) % (uint64_t)n);
            int b = bins[idx];
            nb[b]++;
            if (q_bin[idx]) c1[b]++;
        }
        double hmm = 0.0;
        for (int b = 0; b < B; b++) {
            if (nb[b] > 0) {
                double hb = binary_entropy_from_counts(c1[b], nb[b]);
                hmm += ((double)nb[b] / (double)n) * (hb + 1.0 / (2.0 * (double)nb[b]));
            }
        }
        boots[rep] = hmm;
    }
    qsort(boots, (size_t)n_boot, sizeof(double), qfe_cmp_double);
    if (lo5)   *lo5   = qfe_sorted_percentile(boots, n_boot, 0.05);
    if (ucl95) *ucl95 = qfe_sorted_percentile(boots, n_boot, 0.95);
    if (lo25)  *lo25  = qfe_sorted_percentile(boots, n_boot, 0.025);
    if (hi975) *hi975 = qfe_sorted_percentile(boots, n_boot, 0.975);
    free(boots);
}

static inline double cond_entropy_joint_plug(const uint32_t *states, const int *bins, int n, int B,
                                             int *unique_total) {
    uint32_t *all = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    memcpy(all, states, (size_t)n * sizeof(uint32_t));
    qsort(all, (size_t)n, sizeof(uint32_t), qfe_cmp_u32);
    int uniq = 0;
    for (int i = 0; i < n; i++) {
        if (i == 0 || all[i] != all[i - 1]) uniq++;
    }
    if (unique_total) *unique_total = uniq;

    double h_cond = 0.0;
    uint32_t *buf = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    for (int b = 0; b < B; b++) {
        int nb = 0;
        for (int i = 0; i < n; i++) {
            if (bins[i] == b) buf[nb++] = states[i];
        }
        if (nb == 0) continue;
        qsort(buf, (size_t)nb, sizeof(uint32_t), qfe_cmp_u32);
        double hb = 0.0;
        int i = 0;
        while (i < nb) {
            int j = i + 1;
            while (j < nb && buf[j] == buf[i]) j++;
            double p = (double)(j - i) / (double)nb;
            hb -= p * log(p);
            i = j;
        }
        h_cond += ((double)nb / (double)n) * hb;
    }
    free(buf);
    free(all);
    return h_cond;
}

/* ---- Jacobi Symmetric Eigensolver (n <= 32, sorted ascending) ---- */
static inline void jacobi_eigen_asc(int n, const double *A_in, double *eigvals) {
    double A[32 * 32];
    for (int i = 0; i < n * n; i++) A[i] = A_in[i];
    for (int iter = 0; iter < 500; iter++) {
        int p = 0, q = 1;
        double max_off = 0.0;
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                double val = fabs(A[i * n + j]);
                if (val > max_off) {
                    max_off = val;
                    p = i;
                    q = j;
                }
            }
        }
        if (max_off < 1e-13) break;
        double app = A[p * n + p];
        double aqq = A[q * n + q];
        double apq = A[p * n + q];
        double tau = (aqq - app) / (2.0 * apq);
        double t = (tau >= 0.0) ? 1.0 / (tau + sqrt(1.0 + tau * tau))
                                : -1.0 / (-tau + sqrt(1.0 + tau * tau));
        double c = 1.0 / sqrt(1.0 + t * t);
        double s = t * c;
        A[p * n + p] = app - t * apq;
        A[q * n + q] = aqq + t * apq;
        A[p * n + q] = 0.0;
        A[q * n + p] = 0.0;
        for (int k = 0; k < n; k++) {
            if (k != p && k != q) {
                double akp = A[k * n + p];
                double akq = A[k * n + q];
                A[k * n + p] = A[p * n + k] = c * akp - s * akq;
                A[k * n + q] = A[q * n + k] = s * akp + c * akq;
            }
        }
    }
    for (int i = 0; i < n; i++) eigvals[i] = A[i * n + i];
    qsort(eigvals, (size_t)n, sizeof(double), qfe_cmp_double);
}

#endif /* QFE_CORE_H */
