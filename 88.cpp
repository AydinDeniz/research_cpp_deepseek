#include <vector>
#include <stdexcept>
#include <iostream>

template <typename T>
class Matrix {
private:
    size_t rows_;
    size_t cols_;
    std::vector<std::vector<T>> data_;

public:
    // Constructors
    Matrix(size_t rows, size_t cols) 
        : rows_(rows), cols_(cols), data_(rows, std::vector<T>(cols)) {}

    Matrix(const std::vector<std::vector<T>>& data) 
        : rows_(data.size()), cols_(data.empty() ? 0 : data[0].size()), data_(data) {
        for (const auto& row : data) {
            if (row.size() != cols_) {
                throw std::invalid_argument("All rows must have equal length");
            }
        }
    }

    // Matrix addition
    Matrix<T> operator+(const Matrix<T>& other) const {
        if (rows_ != other.rows_ || cols_ != other.cols_) {
            throw std::invalid_argument("Matrix dimensions must match for addition");
        }
        
        Matrix<T> result(rows_, cols_);
        for (size_t i = 0; i < rows_; ++i) {
            for (size_t j = 0; j < cols_; ++j) {
                result.data_[i][j] = data_[i][j] + other.data_[i][j];
            }
        }
        return result;
    }

    // Matrix multiplication
    Matrix<T> operator*(const Matrix<T>& other) const {
        if (cols_ != other.rows_) {
            throw std::invalid_argument(
                "Columns of first matrix must match rows of second matrix for multiplication");
        }
        
        Matrix<T> result(rows_, other.cols_);
        for (size_t i = 0; i < rows_; ++i) {
            for (size_t j = 0; j < other.cols_; ++j) {
                T sum = 0;
                for (size_t k = 0; k < cols_; ++k) {
                    sum += data_[i][k] * other.data_[k][j];
                }
                result.data_[i][j] = sum;
            }
        }
        return result;
    }

    // Transposition
    Matrix<T> transpose() const {
        Matrix<T> result(cols_, rows_);
        for (size_t i = 0; i < rows_; ++i) {
            for (size_t j = 0; j < cols_; ++j) {
                result.data_[j][i] = data_[i][j];
            }
        }
        return result;
    }

    // Access operators
    std::vector<T>& operator[](size_t index) { return data_[index]; }
    const std::vector<T>& operator[](size_t index) const { return data_[index]; }

    // Dimensions
    size_t rows() const { return rows_; }
    size_t cols() const { return cols_; }

    // Output formatting
    friend std::ostream& operator<<(std::ostream& os, const Matrix<T>& mat) {
        for (size_t i = 0; i < mat.rows_; ++i) {
            for (size_t j = 0; j < mat.cols_; ++j) {
                os << mat.data_[i][j] << " ";
            }
            os << "\n";
        }
        return os;
    }
};
int main() {
    try {
        // Create matrices
        Matrix<int> a({{1, 2}, {3, 4}});
        Matrix<int> b({{5, 6}, {7, 8}});
        
        // Matrix operations
        auto sum = a + b;
        auto product = a * b;
        auto transposed = a.transpose();

        // Output results
        std::cout << "Matrix A:\n" << a
                  << "\nMatrix B:\n" << b
                  << "\nSum:\n" << sum
                  << "\nProduct:\n" << product
                  << "\nTransposed A:\n" << transposed;
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
    return 0;
}