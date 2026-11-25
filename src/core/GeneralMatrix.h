// Dense matrix (port of QuickRoute's JAMA-based GeneralMatrix) - VALUE type.
#pragma once

#include <vector>

namespace fr {

class GeneralMatrix {
public:
    GeneralMatrix() = default;
    GeneralMatrix(int rows, int cols, double fill = 0.0);
    explicit GeneralMatrix(const std::vector<std::vector<double>>& a);
    // Column-packed values (Fortran order), like JAMA's GeneralMatrix(double[] vals, int m).
    GeneralMatrix(const std::vector<double>& columnPacked, int rows);

    static GeneralMatrix identity(int rows, int cols);

    bool isNull() const { return m_ == 0 || n_ == 0; }
    int rowDimension() const { return m_; }
    int columnDimension() const { return n_; }

    double getElement(int i, int j) const { return a_[static_cast<size_t>(i) * n_ + j]; }
    void setElement(int i, int j, double v) { a_[static_cast<size_t>(i) * n_ + j] = v; }
    double& operator()(int i, int j) { return a_[static_cast<size_t>(i) * n_ + j]; }
    double operator()(int i, int j) const { return a_[static_cast<size_t>(i) * n_ + j]; }

    std::vector<std::vector<double>> arrayCopy() const;
    std::vector<double> columnPackedCopy() const;
    std::vector<double> rowPackedCopy() const { return a_; }

    GeneralMatrix copy() const { return *this; }
    GeneralMatrix clone() const { return *this; }

    // Sub-matrix [i0..i1] x [j0..j1] inclusive.
    GeneralMatrix getMatrix(int i0, int i1, int j0, int j1) const;
    void setMatrix(int i0, int i1, int j0, int j1, const GeneralMatrix& x);

    GeneralMatrix transpose() const;
    GeneralMatrix unaryMinus() const;
    GeneralMatrix add(const GeneralMatrix& b) const;
    GeneralMatrix subtract(const GeneralMatrix& b) const;
    GeneralMatrix multiply(double s) const;
    GeneralMatrix multiply(const GeneralMatrix& b) const;
    GeneralMatrix arrayMultiply(const GeneralMatrix& b) const;

    GeneralMatrix operator+(const GeneralMatrix& b) const { return add(b); }
    GeneralMatrix operator-(const GeneralMatrix& b) const { return subtract(b); }
    GeneralMatrix operator*(const GeneralMatrix& b) const { return multiply(b); }
    GeneralMatrix operator*(double s) const { return multiply(s); }
    bool operator==(const GeneralMatrix& o) const { return m_ == o.m_ && n_ == o.n_ && a_ == o.a_; }

    // Least squares / exact solution of A*X = B (LU for square, QR otherwise).
    GeneralMatrix solve(const GeneralMatrix& b) const;
    GeneralMatrix inverse() const;
    double determinant() const;
    int rank() const;
    double trace() const;
    double norm1() const;
    double normInf() const;
    double normF() const;
    double norm2() const;  // largest singular value

private:
    int m_ = 0;
    int n_ = 0;
    std::vector<double> a_;  // row-major
};

}  // namespace fr
