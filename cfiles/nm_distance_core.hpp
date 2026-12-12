#ifndef NM_DISTANCE_CORE_HPP
#define NM_DISTANCE_CORE_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <limits>
#include <memory>
#include <thread>
#include <type_traits>
#include <vector>
#if defined(__AVX__) || defined(__SSE2__) || defined(_M_X64)
#include <immintrin.h>
#endif

namespace nm_distance_core {
using Size = std::size_t;
enum class Metric { Euclidean, Cityblock, Standardized, Cosine, Hamming, Jaccard, Mahalanobis };
#ifndef NM_DISTANCE_MAX_THREADS
#define NM_DISTANCE_MAX_THREADS 4
#endif

// No MATLAB APIs in this translation-independent numerical core. Each worker
// owns disjoint output columns/row tiles; no concurrent reductions or caches.
template<class F> void parallel_for(Size tasks, double work, const F& run) {
    const Size hardware = std::max(1u, std::thread::hardware_concurrency());
    const Size budget = std::min<Size>(NM_DISTANCE_MAX_THREADS, hardware);
    const Size workers = std::min(tasks, std::min(budget, Size(std::max(1.0, std::min(double(budget), work / 2e6)))));
    if (workers <= 1) {
        for (Size task = 0; task < tasks; ++task) run(task);
        return;
    }
    std::vector<std::thread> threads;
    std::vector<std::exception_ptr> errors(workers);
    threads.reserve(workers - 1);
    const auto worker = [&](Size id) {
        try {
            for (Size task = id; task < tasks; task += workers) run(task);
        } catch (...) {
            errors[id] = std::current_exception();
        }
    };
    try {
        for (Size id = 1; id < workers; ++id) threads.emplace_back(worker, id);
    } catch (...) {
        for (auto& thread : threads) thread.join();
        throw;
    }
    worker(0);
    for (auto& thread : threads) thread.join();
    for (const auto& error : errors) if (error) std::rethrow_exception(error);
}

// Preserve the normalise-then-dot convention; no Gram distance or norm-product
// substitution. Separate normalization is in the input's own precision.
template<class T> std::unique_ptr<T[]> normalized(const T* data, Size stride, Size first, Size n, Size d) {
    std::vector<double> sums(n, 0.0);
    std::vector<T> norms(n);
    for (Size k = 0; k < d; ++k) {
        const T* col = data + k*stride + first;
        for (Size i = 0; i < n; ++i) sums[i] += double(col[i]*col[i]);
    }
    for (Size i = 0; i < n; ++i) norms[i] = std::sqrt(T(sums[i]));
    std::unique_ptr<T[]> out(new T[n*d]);
    for (Size k = 0; k < d; ++k) {
        const T* col = data + k*stride + first;
        T* dst = out.get() + k*n;
        for (Size i = 0; i < n; ++i) dst[i] = col[i]/norms[i];
    }
    return out;
}

template<Metric M, class X, class Y, class P, class D>
void accumulate(const X* x, const Y* y, const P* param, Size n, Size q, Size d, D* out, Size outStride) {
    // Coordinates take the class of MATLAB's mixed X-Y arithmetic (T) and a
    // single scale makes the scale single (Scaled). Difference terms are then
    // formed and summed in double, where single-valued operands cannot overflow,
    // and rounded once to D. Cosine keeps the input-precision products.
    using T = D;
    using Scaled = typename std::conditional<std::is_same<T,float>::value || std::is_same<P,float>::value,float,double>::type;
    const Size tile = 512;
    const Size tiles = (n-1)/tile + 1;
    parallel_for(tiles*q, double(n)*double(q)*double(d), [&](Size task) {
        const Size j = task/tiles;
        const Size first = (task%tiles)*tile;
        const Size count = std::min(tile,n-first);
        std::vector<double> sums(count,0.0);
        // Only nominal metrics need separate missingness and denominator state.
        std::vector<double> denominators(M == Metric::Jaccard ? count : 0,0.0);
        std::vector<unsigned char> missing((M == Metric::Hamming || M == Metric::Jaccard) ? count : 0,0);
        for (Size k = 0; k < d; ++k) {
            const X* col = x+k*n+first;
            const T value = T(y[k*q+j]);
            const double v = value;
            switch (M) {
            case Metric::Euclidean:
                for (Size i = 0; i < count; ++i) {
                    const double delta = double(T(col[i]))-v;
                    sums[i] += delta*delta;
                }
                break;
            case Metric::Cityblock:
                for (Size i = 0; i < count; ++i) sums[i] += std::abs(double(T(col[i]))-v);
                break;
            case Metric::Standardized: {
                // A single-valued scale has a normal double reciprocal; +-0,
                // +-Inf and NaN give the division terms (see the double path).
                const double r = 1/double(Scaled(param[k]));
                for (Size i = 0; i < count; ++i) {
                    const double delta = (double(T(col[i]))-v)*r;
                    sums[i] += delta*delta;
                }
                break;
            }
            case Metric::Cosine:
                for (Size i = 0; i < count; ++i) sums[i] += double(T(col[i])*value);
                break;
            case Metric::Hamming:
            case Metric::Jaccard:
                for (Size i = 0; i < count; ++i) {
                    const T a = T(col[i]);
                    missing[i] |= std::isnan(a) || std::isnan(value);
                    sums[i] += (a != value);
                    if (M == Metric::Jaccard) denominators[i] += (a != T(0) || value != T(0));
                }
                break;
            default: break; // Mahalanobis is dispatched separately.
            }
        }
        D* dst = out+j*outStride+first;
        for (Size i = 0; i < count; ++i) {
            switch (M) {
            case Metric::Euclidean:
            case Metric::Standardized: dst[i] = D(std::sqrt(sums[i])); break;
            case Metric::Cityblock: dst[i] = D(sums[i]); break;
            case Metric::Cosine: {
                const T z = T(1)-T(sums[i]);
                dst[i] = z < T(0) ? T(0) : (z > T(2) ? T(2) : z);
                break;
            }
            case Metric::Hamming:
            case Metric::Jaccard: {
                const double denominator = M == Metric::Hamming ? double(d) : denominators[i];
                dst[i] = missing[i] || denominator == 0 ? std::numeric_limits<D>::quiet_NaN() : D(sums[i]/denominator);
                break;
            }
            default: break;
            }
        }
    });
}

// All-double dense metrics: the same IEEE operation per term and the same
// k-ordered double accumulation per output as the generic kernel above, so
// results are bitwise identical; only the loop order and lane width change.
// Explicit lanes do not depend on the optimisation level (MATLAB's MinGW
// -O2 does not auto-vectorise). Serial: per-call threads cost more than this
// work inside MATLAB on Windows.
#if defined(_MSC_VER)
#define NM_DISTANCE_INLINE __forceinline
#else
#define NM_DISTANCE_INLINE inline __attribute__((always_inline))
#endif
// A pack is one lane type and its exact IEEE operations.
struct ScalarPack {
    typedef double type;
    enum { width = 1 };
    static NM_DISTANCE_INLINE type load(const double* p) { return *p; }
    static NM_DISTANCE_INLINE void store(double* p, type v) { *p = v; }
    static NM_DISTANCE_INLINE type set(double v) { return v; }
    static NM_DISTANCE_INLINE type add(type a, type b) { return a+b; }
    static NM_DISTANCE_INLINE type sub(type a, type b) { return a-b; }
    static NM_DISTANCE_INLINE type mul(type a, type b) { return a*b; }
    static NM_DISTANCE_INLINE type div(type a, type b) { return a/b; }
    static NM_DISTANCE_INLINE type abs(type a) { return std::abs(a); }
};
// MinGW-w64 cannot realign spilled 256-bit registers (GCC PR 54412); the tiles
// below do not spill when optimised, so unoptimised MinGW builds use SSE2.
#if defined(__AVX__) && (!defined(__MINGW32__) || defined(__OPTIMIZE__))
struct WidePack {
    typedef __m256d type;
    enum { width = 4 };
    static NM_DISTANCE_INLINE type load(const double* p) { return _mm256_loadu_pd(p); }
    static NM_DISTANCE_INLINE void store(double* p, type v) { _mm256_storeu_pd(p,v); }
    static NM_DISTANCE_INLINE type set(double v) { return _mm256_set1_pd(v); }
    static NM_DISTANCE_INLINE type add(type a, type b) { return _mm256_add_pd(a,b); }
    static NM_DISTANCE_INLINE type sub(type a, type b) { return _mm256_sub_pd(a,b); }
    static NM_DISTANCE_INLINE type mul(type a, type b) { return _mm256_mul_pd(a,b); }
    static NM_DISTANCE_INLINE type div(type a, type b) { return _mm256_div_pd(a,b); }
    static NM_DISTANCE_INLINE type abs(type a) { return _mm256_andnot_pd(_mm256_set1_pd(-0.0),a); }
};
#elif defined(__SSE2__) || defined(_M_X64)
struct WidePack {
    typedef __m128d type;
    enum { width = 2 };
    static NM_DISTANCE_INLINE type load(const double* p) { return _mm_loadu_pd(p); }
    static NM_DISTANCE_INLINE void store(double* p, type v) { _mm_storeu_pd(p,v); }
    static NM_DISTANCE_INLINE type set(double v) { return _mm_set1_pd(v); }
    static NM_DISTANCE_INLINE type add(type a, type b) { return _mm_add_pd(a,b); }
    static NM_DISTANCE_INLINE type sub(type a, type b) { return _mm_sub_pd(a,b); }
    static NM_DISTANCE_INLINE type mul(type a, type b) { return _mm_mul_pd(a,b); }
    static NM_DISTANCE_INLINE type div(type a, type b) { return _mm_div_pd(a,b); }
    static NM_DISTANCE_INLINE type abs(type a) { return _mm_andnot_pd(_mm_set1_pd(-0.0),a); }
};
#else
typedef ScalarPack WidePack;
#endif

// One term of the generic kernel, with the same operand order. With R, s is
// the reciprocal scale and the coordinate difference is multiplied by it.
template<Metric M, bool R, class V>
NM_DISTANCE_INLINE typename V::type term(typename V::type a, typename V::type v, typename V::type s) {
    typedef typename V::type L;
    switch (M) {
    case Metric::Euclidean: { const L t = V::sub(a,v); return V::mul(t,t); }
    case Metric::Cityblock: return V::abs(V::sub(a,v));
    case Metric::Standardized: { const L t = R ? V::mul(V::sub(a,v),s) : V::div(V::sub(a,v),s); return V::mul(t,t); }
    default: return V::mul(a,v); // Cosine of rows normalised by compute().
    }
}
template<int I, class V>
NM_DISTANCE_INLINE typename V::type pick(typename V::type a, typename V::type b, typename V::type c, typename V::type d) {
    return I == 0 ? a : (I == 1 ? b : (I == 2 ? c : d));
}

// QB queries x RV lane vectors of rows over kn features. Accumulator a covers
// query a/RV and lane vector a%RV; named locals rather than arrays keep the
// four accumulators in registers at -O2.
template<class V, Metric M, bool R, int QB, int RV>
void tile(const double* x, Size xs, const double* y, Size ys, const double* s, Size kn, double* c, Size cs) {
    static_assert(QB*RV >= 1 && QB*RV <= 4, "A tile has at most four accumulators.");
    typedef typename V::type L;
    const Size w = V::width;
    double* const p0 = c;
    double* const p1 = c+(QB*RV > 1 ? (1/RV)*cs+(1%RV)*w : 0);
    double* const p2 = c+(QB*RV > 2 ? (2/RV)*cs+(2%RV)*w : 0);
    double* const p3 = c+(QB*RV > 3 ? (3/RV)*cs+(3%RV)*w : 0);
    L c0 = V::load(p0), c1 = c0, c2 = c0, c3 = c0;
    if (QB*RV > 1) c1 = V::load(p1);
    if (QB*RV > 2) c2 = V::load(p2);
    if (QB*RV > 3) c3 = V::load(p3);
    for (Size k = 0; k < kn; ++k) {
        const double* xk = x+k*xs;
        const double* yk = y+k*ys;
        const L a0 = V::load(xk);
        const L a1 = RV > 1 ? V::load(xk+w) : a0;
        const L a2 = RV > 2 ? V::load(xk+2*w) : a0;
        const L a3 = RV > 3 ? V::load(xk+3*w) : a0;
        const L v0 = V::set(yk[0]);
        const L v1 = QB > 1 ? V::set(yk[1]) : v0;
        const L v2 = QB > 2 ? V::set(yk[2]) : v0;
        const L v3 = QB > 3 ? V::set(yk[3]) : v0;
        const L sk = M == Metric::Standardized ? V::set(s[k]) : v0;
        c0 = V::add(c0,term<M,R,V>(pick<0%RV,V>(a0,a1,a2,a3),pick<0/RV,V>(v0,v1,v2,v3),sk));
        if (QB*RV > 1) c1 = V::add(c1,term<M,R,V>(pick<1%RV,V>(a0,a1,a2,a3),pick<1/RV,V>(v0,v1,v2,v3),sk));
        if (QB*RV > 2) c2 = V::add(c2,term<M,R,V>(pick<2%RV,V>(a0,a1,a2,a3),pick<2/RV,V>(v0,v1,v2,v3),sk));
        if (QB*RV > 3) c3 = V::add(c3,term<M,R,V>(pick<3%RV,V>(a0,a1,a2,a3),pick<3/RV,V>(v0,v1,v2,v3),sk));
    }
    V::store(p0,c0);
    if (QB*RV > 1) V::store(p1,c1);
    if (QB*RV > 2) V::store(p2,c2);
    if (QB*RV > 3) V::store(p3,c3);
}
// All n rows of one query group: full lane vectors first, then scalar rows.
template<Metric M, bool R, int QB>
void group(const double* x, Size n, const double* y, Size ys, const double* s, Size kn, double* c, Size cs) {
    const Size w = WidePack::width;
    Size i = 0;
    for (; i+(4/QB)*w <= n; i += (4/QB)*w) tile<WidePack,M,R,QB,4/QB>(x+i,n,y,ys,s,kn,c+i,cs);
    for (; i+w <= n; i += w) tile<WidePack,M,R,QB,1>(x+i,n,y,ys,s,kn,c+i,cs);
    for (; i < n; ++i) tile<ScalarPack,M,R,QB,1>(x+i,n,y,ys,s,kn,c+i,cs);
}
// s is the scale vector, or its reciprocal with R (Standardized only).
template<Metric M, bool R>
void dense(const double* x, const double* y, const double* s, Size n, Size q, Size d, double* out, Size outStride) {
    typedef WidePack V;
    const Size w = V::width;
    for (Size j = 0; j < q; ++j) std::fill(out+j*outStride,out+j*outStride+n,0.0);
    if (q == 1) {
        // Single query: the generic column sweep, streaming X in memory order.
        for (Size i0 = 0; i0 < n; i0 += 512) {
            const Size i1 = std::min<Size>(n,i0+512);
            for (Size k = 0; k < d; ++k) {
                const double* col = x+k*n;
                const double sk = M == Metric::Standardized ? s[k] : 0.0;
                const V::type v = V::set(y[k]), sv = V::set(sk);
                Size i = i0;
                for (; i+w <= i1; i += w) V::store(out+i,V::add(V::load(out+i),term<M,R,V>(V::load(col+i),v,sv)));
                for (; i < i1; ++i) out[i] = ScalarPack::add(out[i],term<M,R,ScalarPack>(col[i],y[k],sk));
            }
        }
    } else {
        // Query groups of up to four share each 8-feature X panel (contiguous
        // and cache resident), so X is read from memory once and in order.
        const Size features = 8;
        for (Size k0 = 0; k0 < d; k0 += features) {
            const Size kn = std::min(features,d-k0);
            const double* xk = x+k0*n;
            const double* yk = y+k0*q;
            const double* sk = M == Metric::Standardized ? s+k0 : s;
            Size j = 0;
            for (; j+4 <= q; j += 4) group<M,R,4>(xk,n,yk+j,q,sk,kn,out+j*outStride,outStride);
            switch (q-j) {
            case 3: group<M,R,3>(xk,n,yk+j,q,sk,kn,out+j*outStride,outStride); break;
            case 2: group<M,R,2>(xk,n,yk+j,q,sk,kn,out+j*outStride,outStride); break;
            case 1: group<M,R,1>(xk,n,yk+j,q,sk,kn,out+j*outStride,outStride); break;
            default: break;
            }
        }
    }
    for (Size j = 0; j < q; ++j) {
        double* dst = out+j*outStride;
        for (Size i = 0; i < n; ++i) {
            switch (M) {
            case Metric::Euclidean:
            case Metric::Standardized: dst[i] = std::sqrt(dst[i]); break;
            case Metric::Cosine: {
                const double z = 1.0-dst[i];
                dst[i] = z < 0.0 ? 0.0 : (z > 2.0 ? 2.0 : z);
                break;
            }
            default: break; // Cityblock keeps the sum.
            }
        }
    }
}

template<Metric M>
typename std::enable_if<M == Metric::Euclidean || M == Metric::Cityblock ||
    M == Metric::Standardized || M == Metric::Cosine>::type
accumulate(const double* x, const double* y, const double* param, Size n, Size q, Size d, double* out, Size outStride) {
    if (M != Metric::Standardized) return dense<M,false>(x,y,param,n,q,d,out,outStride);
    // Standardized: ((x-y)*(1/s))^2, with 1/s computed once per call. For
    // s = +-0, +-Inf and NaN the reciprocal (+-Inf, +-0, NaN) gives exactly
    // the division terms: Inf, or NaN where x == y, for zero scales; 0, or NaN
    // for infinite differences, for infinite scales; NaN for NaN scales.
    // 1/s is a normal number for 2^-1022 <= |s| <= 2^1022. If any scale is
    // subnormal or above 2^1022 (1/s overflows or is subnormal), the whole
    // call keeps exact division.
    const double lo = std::numeric_limits<double>::min(), hi = 1/lo;
    const double inf = std::numeric_limits<double>::infinity();
    for (Size k = 0; k < d; ++k) {
        const double a = std::abs(param[k]);
        if ((a > 0 && a < lo) || (a > hi && a < inf)) return dense<M,false>(x,y,param,n,q,d,out,outStride);
    }
    typedef WidePack V;
    const Size w = V::width;
    std::unique_ptr<double[]> r(new double[d]);
    Size k = 0;
    for (; k+w <= d; k += w) V::store(r.get()+k,V::div(V::set(1.0),V::load(param+k)));
    for (; k < d; ++k) r[k] = 1/param[k];
    dense<M,true>(x,y,r.get(),n,q,d,out,outStride);
}

// R is the upper triangular Cholesky factor of the MATLAB covariance.
// Direct differences precede the solve (no pre-whitening cancellation).
template<class X, class Y, class P, class D>
void mahalanobis(const X* x, const Y* y, const P* r, Size n, Size q, Size d, D* out) {
    using T = typename std::conditional<std::is_same<D,float>::value || std::is_same<P,float>::value,float,double>::type;
    parallel_for(q,double(n)*double(q)*double(d)*double(d),[&](Size j) {
        std::vector<T> z(d);
        for (Size i = 0; i < n; ++i) {
            double sum = 0;
            for (Size k = 0; k < d; ++k) {
                T v = T(D(x[k*n+i])-D(y[k*q+j]));
                for (Size l = 0; l < k; ++l) v -= z[l]*T(r[k*d+l]);
                z[k] = v/T(r[k*d+k]);
                sum += double(z[k]*z[k]);
            }
            out[j*n+i] = D(std::sqrt(T(sum)));
        }
    });
}

template<class X, class Y, class P, class D>
void compute(const X* x, const Y* y, const P* param, Size n, Size q, Size d, Metric metric, D* out) {
    if (n == 0 || q == 0) return;
    switch (metric) {
    case Metric::Euclidean: accumulate<Metric::Euclidean>(x,y,param,n,q,d,out,n); break;
    case Metric::Cityblock: accumulate<Metric::Cityblock>(x,y,param,n,q,d,out,n); break;
    case Metric::Standardized: accumulate<Metric::Standardized>(x,y,param,n,q,d,out,n); break;
    case Metric::Cosine: {
        // Normalization is reused across queries, with bounded copies for
        // imaging matrices. No additional full-size difference matrix.
        const Size block = std::max<Size>(1,8000000/std::max<Size>(1,d));
        for (Size j = 0; j < q; j += std::min(block,q-j)) {
            const Size cols = std::min(block,q-j);
            auto b = normalized(y,q,j,cols,d);
            for (Size i = 0; i < n; i += std::min(block,n-i)) {
                const Size rows = std::min(block,n-i);
                auto a = normalized(x,n,i,rows,d);
                accumulate<Metric::Cosine>(a.get(),b.get(),param,rows,cols,d,out+j*n+i,n);
            }
        }
        break;
    }
    case Metric::Hamming: accumulate<Metric::Hamming>(x,y,param,n,q,d,out,n); break;
    case Metric::Jaccard: accumulate<Metric::Jaccard>(x,y,param,n,q,d,out,n); break;
    case Metric::Mahalanobis: mahalanobis(x,y,param,n,q,d,out); break;
    }
}
} // namespace nm_distance_core
#endif
