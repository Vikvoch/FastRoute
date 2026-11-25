#include "core/GeneralMatrix.h"

#include "core/Foundation.h"

#include <algorithm>
#include <cmath>

namespace fr {

GeneralMatrix::GeneralMatrix(int rows, int cols, double fill) : m_(rows), n_(cols), a_(static_cast<size_t>(rows) * cols, fill) {}

GeneralMatrix::GeneralMatrix(const std::vector<std::vector<double>>& a) {
    m_ = static_cast<int>(a.size());
    n_ = m_ ? static_cast<int>(a[0].size()) : 0;
    a_.resize(static_cast<size_t>(m_) * n_);
    for (int i = 0; i < m_; i++) {
        if (static_cast<int>(a[i].size()) != n_) throw Exception("All rows must have the same length.");
        for (int j = 0; j < n_; j++) (*this)(i, j) = a[i][j];
    }
}

GeneralMatrix::GeneralMatrix(const std::vector<double>& vals, int rows) {
    m_ = rows;
    n_ = rows ? static_cast<int>(vals.size()) / rows : 0;
    if (m_ * n_ != static_cast<int>(vals.size())) throw Exception("Array length must be a multiple of m.");
    a_.resize(vals.size());
    for (int i = 0; i < m_; i++)
        for (int j = 0; j < n_; j++) (*this)(i, j) = vals[i + j * static_cast<size_t>(m_)];
}

GeneralMatrix GeneralMatrix::identity(int rows, int cols) {
    GeneralMatrix r(rows, cols);
    for (int i = 0; i < std::min(rows, cols); i++) r(i, i) = 1.0;
    return r;
}

std::vector<std::vector<double>> GeneralMatrix::arrayCopy() const {
    std::vector<std::vector<double>> r(m_, std::vector<double>(n_));
    for (int i = 0; i < m_; i++)
        for (int j = 0; j < n_; j++) r[i][j] = (*this)(i, j);
    return r;
}

std::vector<double> GeneralMatrix::columnPackedCopy() const {
    std::vector<double> r(a_.size());
    for (int i = 0; i < m_; i++)
        for (int j = 0; j < n_; j++) r[i + j * static_cast<size_t>(m_)] = (*this)(i, j);
    return r;
}

GeneralMatrix GeneralMatrix::getMatrix(int i0, int i1, int j0, int j1) const {
    GeneralMatrix r(i1 - i0 + 1, j1 - j0 + 1);
    for (int i = i0; i <= i1; i++)
        for (int j = j0; j <= j1; j++) r(i - i0, j - j0) = (*this)(i, j);
    return r;
}

void GeneralMatrix::setMatrix(int i0, int i1, int j0, int j1, const GeneralMatrix& x) {
    for (int i = i0; i <= i1; i++)
        for (int j = j0; j <= j1; j++) (*this)(i, j) = x(i - i0, j - j0);
}

GeneralMatrix GeneralMatrix::transpose() const {
    GeneralMatrix r(n_, m_);
    for (int i = 0; i < m_; i++)
        for (int j = 0; j < n_; j++) r(j, i) = (*this)(i, j);
    return r;
}

GeneralMatrix GeneralMatrix::unaryMinus() const { return multiply(-1.0); }

GeneralMatrix GeneralMatrix::add(const GeneralMatrix& b) const {
    if (b.m_ != m_ || b.n_ != n_) throw Exception("GeneralMatrix dimensions must agree.");
    GeneralMatrix r(*this);
    for (size_t k = 0; k < a_.size(); k++) r.a_[k] += b.a_[k];
    return r;
}

GeneralMatrix GeneralMatrix::subtract(const GeneralMatrix& b) const {
    if (b.m_ != m_ || b.n_ != n_) throw Exception("GeneralMatrix dimensions must agree.");
    GeneralMatrix r(*this);
    for (size_t k = 0; k < a_.size(); k++) r.a_[k] -= b.a_[k];
    return r;
}

GeneralMatrix GeneralMatrix::multiply(double s) const {
    GeneralMatrix r(*this);
    for (double& v : r.a_) v *= s;
    return r;
}

GeneralMatrix GeneralMatrix::arrayMultiply(const GeneralMatrix& b) const {
    if (b.m_ != m_ || b.n_ != n_) throw Exception("GeneralMatrix dimensions must agree.");
    GeneralMatrix r(*this);
    for (size_t k = 0; k < a_.size(); k++) r.a_[k] *= b.a_[k];
    return r;
}

GeneralMatrix GeneralMatrix::multiply(const GeneralMatrix& b) const {
    if (b.m_ != n_) throw Exception("GeneralMatrix inner dimensions must agree.");
    GeneralMatrix r(m_, b.n_);
    for (int i = 0; i < m_; i++)
        for (int j = 0; j < b.n_; j++) {
            double s = 0.0;
            for (int k = 0; k < n_; k++) s += (*this)(i, k) * b(k, j);
            r(i, j) = s;
        }
    return r;
}

namespace {

// LU decomposition with partial pivoting (JAMA "left-looking" Doolittle).
struct LU {
    GeneralMatrix lu;
    std::vector<int> piv;
    int pivsign = 1;
    int m = 0, n = 0;

    explicit LU(const GeneralMatrix& a) : lu(a), m(a.rowDimension()), n(a.columnDimension()) {
        piv.resize(m);
        for (int i = 0; i < m; i++) piv[i] = i;
        std::vector<double> col(m);
        for (int j = 0; j < n; j++) {
            for (int i = 0; i < m; i++) col[i] = lu(i, j);
            for (int i = 0; i < m; i++) {
                const int kmax = std::min(i, j);
                double s = 0.0;
                for (int k = 0; k < kmax; k++) s += lu(i, k) * col[k];
                lu(i, j) = col[i] -= s;
            }
            int p = j;
            for (int i = j + 1; i < m; i++)
                if (std::abs(col[i]) > std::abs(col[p])) p = i;
            if (p != j) {
                for (int k = 0; k < n; k++) std::swap(lu(p, k), lu(j, k));
                std::swap(piv[p], piv[j]);
                pivsign = -pivsign;
            }
            if (j < m && lu(j, j) != 0.0)
                for (int i = j + 1; i < m; i++) lu(i, j) /= lu(j, j);
        }
    }

    bool isNonsingular() const {
        for (int j = 0; j < n; j++)
            if (lu(j, j) == 0.0) return false;
        return true;
    }

    double det() const {
        double d = pivsign;
        for (int j = 0; j < n; j++) d *= lu(j, j);
        return d;
    }

    GeneralMatrix solve(const GeneralMatrix& b) const {
        if (b.rowDimension() != m) throw Exception("Matrix row dimensions must agree.");
        if (!isNonsingular()) throw Exception("Matrix is singular.");
        const int nx = b.columnDimension();
        GeneralMatrix x(n, nx);
        for (int i = 0; i < n; i++)
            for (int j = 0; j < nx; j++) x(i, j) = b(piv[i], j);
        for (int k = 0; k < n; k++)
            for (int i = k + 1; i < n; i++)
                for (int j = 0; j < nx; j++) x(i, j) -= x(k, j) * lu(i, k);
        for (int k = n - 1; k >= 0; k--) {
            for (int j = 0; j < nx; j++) x(k, j) /= lu(k, k);
            for (int i = 0; i < k; i++)
                for (int j = 0; j < nx; j++) x(i, j) -= x(k, j) * lu(i, k);
        }
        return x;
    }
};

// Householder QR decomposition (JAMA).
struct QR {
    GeneralMatrix qr;
    std::vector<double> rdiag;
    int m = 0, n = 0;

    explicit QR(const GeneralMatrix& a) : qr(a), m(a.rowDimension()), n(a.columnDimension()), rdiag(a.columnDimension()) {
        for (int k = 0; k < n; k++) {
            double nrm = 0.0;
            for (int i = k; i < m; i++) nrm = std::hypot(nrm, qr(i, k));
            if (nrm != 0.0) {
                if (qr(k, k) < 0) nrm = -nrm;
                for (int i = k; i < m; i++) qr(i, k) /= nrm;
                qr(k, k) += 1.0;
                for (int j = k + 1; j < n; j++) {
                    double s = 0.0;
                    for (int i = k; i < m; i++) s += qr(i, k) * qr(i, j);
                    s = -s / qr(k, k);
                    for (int i = k; i < m; i++) qr(i, j) += s * qr(i, k);
                }
            }
            rdiag[k] = -nrm;
        }
    }

    bool isFullRank() const {
        for (int j = 0; j < n; j++)
            if (rdiag[j] == 0.0) return false;
        return true;
    }

    GeneralMatrix solve(const GeneralMatrix& b) const {
        if (b.rowDimension() != m) throw Exception("GeneralMatrix row dimensions must agree.");
        if (!isFullRank()) throw Exception("Matrix is rank deficient.");
        const int nx = b.columnDimension();
        GeneralMatrix x(b);
        for (int k = 0; k < n; k++)
            for (int j = 0; j < nx; j++) {
                double s = 0.0;
                for (int i = k; i < m; i++) s += qr(i, k) * x(i, j);
                s = -s / qr(k, k);
                for (int i = k; i < m; i++) x(i, j) += s * qr(i, k);
            }
        for (int k = n - 1; k >= 0; k--) {
            for (int j = 0; j < nx; j++) x(k, j) /= rdiag[k];
            for (int i = 0; i < k; i++)
                for (int j = 0; j < nx; j++) x(i, j) -= x(k, j) * qr(i, k);
        }
        return x.getMatrix(0, n - 1, 0, nx - 1);
    }
};

// Singular values via one-sided Jacobi (sufficient for rank / norm2).
std::vector<double> singularValues(const GeneralMatrix& in) {
    GeneralMatrix a = in.rowDimension() >= in.columnDimension() ? in : in.transpose();
    const int m = a.rowDimension(), n = a.columnDimension();
    for (int sweep = 0; sweep < 60; sweep++) {
        double off = 0.0;
        for (int p = 0; p < n - 1; p++)
            for (int q = p + 1; q < n; q++) {
                double alpha = 0, beta = 0, gamma = 0;
                for (int i = 0; i < m; i++) {
                    alpha += a(i, p) * a(i, p);
                    beta += a(i, q) * a(i, q);
                    gamma += a(i, p) * a(i, q);
                }
                if (gamma == 0.0) continue;
                off = std::max(off, std::abs(gamma) / std::sqrt(alpha * beta));
                const double zeta = (beta - alpha) / (2.0 * gamma);
                const double t = (zeta >= 0 ? 1.0 : -1.0) / (std::abs(zeta) + std::sqrt(1.0 + zeta * zeta));
                const double c = 1.0 / std::sqrt(1.0 + t * t), s = c * t;
                for (int i = 0; i < m; i++) {
                    const double x = a(i, p), y = a(i, q);
                    a(i, p) = c * x - s * y;
                    a(i, q) = s * x + c * y;
                }
            }
        if (off < 1e-15) break;
    }
    std::vector<double> sv(n);
    for (int j = 0; j < n; j++) {
        double s = 0;
        for (int i = 0; i < m; i++) s += a(i, j) * a(i, j);
        sv[j] = std::sqrt(s);
    }
    std::sort(sv.rbegin(), sv.rend());
    return sv;
}

}  // namespace

GeneralMatrix GeneralMatrix::solve(const GeneralMatrix& b) const { return m_ == n_ ? LU(*this).solve(b) : QR(*this).solve(b); }

GeneralMatrix GeneralMatrix::inverse() const { return solve(identity(m_, m_)); }

double GeneralMatrix::determinant() const {
    if (m_ != n_) throw Exception("Matrix must be square.");
    return LU(*this).det();
}

int GeneralMatrix::rank() const {
    const auto sv = singularValues(*this);
    if (sv.empty()) return 0;
    const double tol = std::max(m_, n_) * sv[0] * std::pow(2.0, -52.0);
    int r = 0;
    for (double s : sv)
        if (s > tol) r++;
    return r;
}

double GeneralMatrix::trace() const {
    double t = 0;
    for (int i = 0; i < std::min(m_, n_); i++) t += (*this)(i, i);
    return t;
}

double GeneralMatrix::norm1() const {
    double f = 0;
    for (int j = 0; j < n_; j++) {
        double s = 0;
        for (int i = 0; i < m_; i++) s += std::abs((*this)(i, j));
        f = std::max(f, s);
    }
    return f;
}

double GeneralMatrix::normInf() const {
    double f = 0;
    for (int i = 0; i < m_; i++) {
        double s = 0;
        for (int j = 0; j < n_; j++) s += std::abs((*this)(i, j));
        f = std::max(f, s);
    }
    return f;
}

double GeneralMatrix::normF() const {
    double f = 0;
    for (double v : a_) f = std::hypot(f, v);
    return f;
}

double GeneralMatrix::norm2() const {
    const auto sv = singularValues(*this);
    return sv.empty() ? 0.0 : sv[0];
}

}  // namespace fr
