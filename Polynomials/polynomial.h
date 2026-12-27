//
// Created by Kirk Haller on 7/9/20.
//

#ifndef MULTIVARIATE_POLYNOMIALS_POLYNOMIAL_H
#define MULTIVARIATE_POLYNOMIALS_POLYNOMIAL_H

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "../utilities/kbnsum.h"
#include "Multiindex.h"
#include "../Geometry/point.h"


#define d_polynomial_coefficient_tol 0.000000001
#define coefficient_t std::vector<std::pair<Multi_index, double>>

struct monomial_term {
    Multi_index exponent;
    double coefficient;
};


class Polynomial {
private:
    // Kept sorted in strictly ascending order by Multi_index (operator<).
    coefficient_t coefficients;
    std::string description;

    [[nodiscard]] coefficient_t::const_iterator find_term(const Multi_index &exponent) const {
        return std::lower_bound(coefficients.begin(), coefficients.end(), exponent,
                                [](const auto &term, const Multi_index &key) {
                                    return term.first < key;
                                });
    }

    [[nodiscard]] coefficient_t::iterator find_term(const Multi_index &exponent) {
        return std::lower_bound(coefficients.begin(), coefficients.end(), exponent,
                                [](const auto &term, const Multi_index &key) {
                                    return term.first < key;
                                });
    }

public:
    Polynomial() = default;

    Polynomial(const Polynomial &poly_in) = default;

    explicit Polynomial(const Polynomial *poly_in) {
        assert(poly_in != nullptr);
        coefficients = poly_in->coefficients;
    }

    explicit Polynomial(coefficient_t &map_in) {
        coefficients = map_in;
        std::sort(coefficients.begin(), coefficients.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
    }

    explicit Polynomial(const std::string &string_in);

    [[nodiscard]] long get_size() const {
        return coefficients.size();
    }

    std::string get_description() {
        if (description.empty()) {
            describe();
        }
        return description;
    }

    [[nodiscard]] monomial_term leading_term() const;

    [[nodiscard]] int get_degree() const {
        if (coefficients.empty())
            return 0;

        return leading_term().exponent.get_degree();
    }

    [[nodiscard]] int dimension() const {
        if (!coefficients.empty()) {
            return coefficients.begin()->first.dimension();
        }
        return 0;
    }

    [[nodiscard]] bool is_zero() const;

    void clear_zero_terms();

    [[nodiscard]] double evaluate(const Point &point) const;

    [[nodiscard]] Polynomial derivative(int direction) const;

    std::string_view describe();

    // returns the remainder, if quotient is wanted, it will be returned as argument.
    Polynomial divided_by(const Polynomial &poly_in, Polynomial *quotient = nullptr) const;

    // operator assignments
    void add_multiply(double scalar, const Polynomial &poly_in);

    void subtract_multiply(double scalar, const Polynomial &poly_in);

    Polynomial operator+(const Polynomial &rh) const;

    Polynomial operator-(const Polynomial &rh) const;

    Polynomial &operator+=(const Polynomial &rhs);

    Polynomial &operator-=(const Polynomial &rhs);

    Polynomial &operator*=(double scale);

    bool operator==(const Polynomial& rhs) const;

    // A structure to allow get/set using the bracket operator.
    // Thanks to: andreagriffini.com
    struct PolynomialBracketProxy {
        Polynomial &poly;
        Multi_index &index;

        PolynomialBracketProxy(Polynomial &poly_in, Multi_index &index_in) : poly(poly_in), index(index_in) {}

        //This is the get operator
        operator double() { // NOLINT(google-explicit-constructor,readability-make-member-function-const)
            return poly.get_coefficient(index);
        }

        //This is the set operator
        double &operator=(const double value) const
        { // NOLINT(misc-unconventional-assign-operator)
            return poly.set_coefficient(index, value);
        }

        // operator functions (single lookup via find_term)
        double &operator+=(const double value) {
            if (!poly.coefficients.empty() && poly.coefficients.front().first.dimension() != index.dimension())
                throw std::invalid_argument("Exponent's dimensions mismatch rest of polynomial.");
            auto it = poly.find_term(index);
            if (it != poly.coefficients.end() && it->first == index) {
                KBNSum sum(value);
                sum.add(it->second);
                it->second = sum.value();
                return it->second;
            }
            return poly.coefficients.insert(it, {index, value})->second;
        }

        double &operator-=(const double value) {
            return operator+=(-value);
        }

        double &operator*=(const double value) {
            if (!poly.coefficients.empty() && poly.coefficients.front().first.dimension() != index.dimension())
                throw std::invalid_argument("Exponent's dimensions mismatch rest of polynomial.");
            auto it = poly.find_term(index);
            if (it != poly.coefficients.end() && it->first == index) {
                it->second *= value;
                return it->second;
            }
            return poly.coefficients.insert(it, {index, 0.0})->second;
        }

        bool operator==(const double rhs_value) const {
            double poly_coefficient = poly.get_coefficient(index);
            return poly_coefficient == rhs_value;
        }

        bool operator!=(const double rhs_value) const {
            double poly_coefficient = poly.get_coefficient(index);
            return poly_coefficient != rhs_value;
        }

        bool operator==(const PolynomialBracketProxy rhs) const {
            double poly_coefficient = poly.get_coefficient(index);
            double rhs_coefficient = rhs.poly.get_coefficient(rhs.index);
            return poly_coefficient == rhs_coefficient;
        }

        bool operator!=(const PolynomialBracketProxy rhs) const {
            double poly_coefficient = poly.get_coefficient(index);
            double rhs_coefficient = rhs.poly.get_coefficient(rhs.index);
            return poly_coefficient != rhs_coefficient;
        }


    };

    PolynomialBracketProxy operator[](Multi_index &index) {
        return PolynomialBracketProxy(*this, index);
    }

    double &set_coefficient(const Multi_index &exponent, double coefficient) {
        if (!coefficients.empty() && coefficients.front().first.dimension() != exponent.dimension())
            throw std::invalid_argument("Exponent's dimensions mismatch rest of polynomial.");
        auto it = find_term(exponent);
        if (it != coefficients.end() && it->first == exponent) {
            it->second = coefficient;
            return it->second;
        }
        auto inserted = coefficients.insert(it, {exponent, coefficient});
        return inserted->second;
    }

    [[nodiscard]] double get_coefficient(const Multi_index &exponent) const;

    Polynomial multiply_by_monomial(Multi_index &index, double coefficient) const;
};


#endif //MULTIVARIATE_POLYNOMIALS_POLYNOMIAL_H
