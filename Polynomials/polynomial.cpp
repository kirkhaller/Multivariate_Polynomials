//
// Created by Kirk Haller on 7/9/20.
//

#include <string>
#include "polynomial.h"
#include "../utilities/utilities.h"

Polynomial::Polynomial(const std::string &string_in) {
    if (!parse_polynomial_string(string_in, &coefficients)) {
        throw std::invalid_argument("Invalid String: " + string_in);
    }
}

bool Polynomial::is_zero() const {
    return !std::any_of(coefficients.begin(), coefficients.end(),
                        [](const auto &term) { return abs(term.second) > d_polynomial_coefficient_tol; });

}

double Polynomial::evaluate(const Point &point) const {
    KBNSum value_out(0.0);

    for (const auto &term : coefficients) {
        // coefficient * x^(exponent)
        double term_value = term.second * point.power(const_cast<Multi_index &>(term.first));
        value_out.add(term_value);
    }

    return value_out.value();
}

Polynomial Polynomial::multiply_by_monomial(Multi_index &index, double coefficient) const {
    Polynomial poly_out;
    poly_out.coefficients.reserve(coefficients.size());
    for (const auto &term : coefficients) {
        // Adding a constant multi-index preserves monomial ordering.
        poly_out.coefficients.emplace_back(term.first + index, coefficient * term.second);
    }
    return poly_out;
}

Polynomial Polynomial::derivative(int direction) const {
    if (get_degree() == 0 || coefficients.empty())
        return {};

    Polynomial derivative;
    derivative.coefficients.reserve(coefficients.size());
    Multi_index dir(coefficients.front().first.dimension(), direction);
    for (const auto &term: coefficients) {
        if (term.first.get_value(direction) > 0) {
            Multi_index shifted_multi_index = term.first - dir;
            derivative.coefficients.emplace_back(shifted_multi_index,
                                                 term.second * term.first.get_value(direction));
        }
    }
    return derivative;
}

double Polynomial::get_coefficient(const Multi_index &exponent) const {
    auto found = find_term(exponent);
    if (found != coefficients.end() && found->first == exponent) {
        return found->second;
    }
    return 0;
}

namespace {
coefficient_t merge_add_multiply(const coefficient_t &lhs, double scalar, const coefficient_t &rhs) {
    if (!lhs.empty() && !rhs.empty() &&
        lhs.front().first.dimension() != rhs.front().first.dimension()) {
        throw std::invalid_argument("Exponent's dimensions mismatch rest of polynomial.");
    }

    coefficient_t merged;
    merged.reserve(lhs.size() + rhs.size());

    size_t i = 0;
    size_t j = 0;
    while (i < lhs.size() && j < rhs.size()) {
        const auto &a = lhs[i];
        const auto &b = rhs[j];
        if (a.first == b.first) {
            KBNSum sum(a.second);
            sum.add(scalar * b.second);
            merged.emplace_back(a.first, sum.value());
            ++i;
            ++j;
        } else if (a.first < b.first) {
            merged.emplace_back(a);
            ++i;
        } else {
            merged.emplace_back(b.first, scalar * b.second);
            ++j;
        }
    }
    while (i < lhs.size()) {
        merged.emplace_back(lhs[i++]);
    }
    while (j < rhs.size()) {
        const auto &b = rhs[j++];
        merged.emplace_back(b.first, scalar * b.second);
    }
    return merged;
}
} // namespace

Polynomial Polynomial::operator+(const Polynomial &rhs) const {
    if (rhs.coefficients.empty()) {
        return *this;
    }
    Polynomial poly_out;
    poly_out.coefficients = merge_add_multiply(coefficients, 1.0, rhs.coefficients);
    return poly_out;
}

Polynomial Polynomial::operator-(const Polynomial &rhs) const {
    if (rhs.coefficients.empty()) {
        return *this;
    }
    Polynomial poly_out;
    poly_out.coefficients = merge_add_multiply(coefficients, -1.0, rhs.coefficients);
    return poly_out;
}

Polynomial &Polynomial::operator+=(const Polynomial &rhs) {
    add_multiply(1.0, rhs);
    return *this;
}

Polynomial &Polynomial::operator-=(const Polynomial &rhs) {
    add_multiply(-1.0, rhs);
    return *this;
}

Polynomial &Polynomial::operator*=(double value) {
    for (auto &term: coefficients) {
        term.second *= value;
    }

    return *this;
}

bool Polynomial::operator==(const Polynomial &rhs) const {
    size_t i = 0;
    size_t j = 0;
    while (i < coefficients.size() && j < rhs.coefficients.size()) {
        const auto &a = coefficients[i];
        const auto &b = rhs.coefficients[j];
        if (a.first == b.first) {
            if (fabs(a.second - b.second) > d_polynomial_coefficient_tol) {
                return false;
            }
            ++i;
            ++j;
        } else if (a.first < b.first) {
            if (fabs(a.second) > d_polynomial_coefficient_tol) {
                return false;
            }
            ++i;
        } else {
            if (fabs(b.second) > d_polynomial_coefficient_tol) {
                return false;
            }
            ++j;
        }
    }
    while (i < coefficients.size()) {
        if (fabs(coefficients[i].second) > d_polynomial_coefficient_tol) {
            return false;
        }
        ++i;
    }
    while (j < rhs.coefficients.size()) {
        if (fabs(rhs.coefficients[j].second) > d_polynomial_coefficient_tol) {
            return false;
        }
        ++j;
    }

    return true;
}

monomial_term Polynomial::leading_term() const {
    monomial_term term_out;

    for (auto term = coefficients.rbegin(); term != coefficients.rend(); term++) {
        if (abs(term->second) > d_polynomial_coefficient_tol) {
            term_out.coefficient = term->second;
            term_out.exponent = term->first;
            return term_out;
        }
    }
    term_out.coefficient = 0;
    term_out.exponent = Multi_index();
    return term_out;
}

std::string_view Polynomial::describe() {
    std::string connector;
    description = "";

    for (auto term = coefficients.rbegin(); term != coefficients.rend(); term++) {
        if (fabs(term->second) > d_polynomial_coefficient_tol) {
            double value = term->second;
            description += connector + std::to_string(value) + " x^" + (term->first).description();
            if (connector.empty()) {
                connector = " + ";
            }
        }
    }

    return description;
}

void Polynomial::add_multiply(double scalar, const Polynomial &poly_in) {
    if (poly_in.coefficients.empty() || scalar == 0.0) {
        return;
    }
    coefficients = merge_add_multiply(coefficients, scalar, poly_in.coefficients);
}

void Polynomial::subtract_multiply(double scalar, const Polynomial &poly_in) {
    add_multiply(-scalar, poly_in);
}

void Polynomial::clear_zero_terms() {
    std::erase_if(coefficients, [](const auto &item) {
        auto const&[coefficient, value] = item;
        return fabs(value) < 0.1 * d_polynomial_coefficient_tol;
    });
}

Polynomial Polynomial::divided_by(const Polynomial &poly_in, Polynomial *quotient) const {
    Polynomial remainder = Polynomial(*this);
    if (this->is_zero()) {
        return remainder;
    }

    monomial_term leading_term_in = poly_in.leading_term();
    Multi_index working_term = leading_term().exponent;
    while (!(working_term < leading_term_in.exponent)) {
        auto it = remainder.find_term(working_term);
        if (it == remainder.coefficients.end() || !(it->first == working_term)) {
            break;
        }

        if (leading_term_in.exponent.divides(working_term)) {
            Multi_index dividing_term = working_term - leading_term_in.exponent;
            double value = it->second / leading_term_in.coefficient;
            if (quotient != nullptr) {
                (*quotient)[dividing_term] = value;
            }
            Polynomial working_poly = poly_in.multiply_by_monomial(dividing_term, value);
            remainder -= working_poly;
        }

        if (remainder.coefficients.empty() || working_term == remainder.coefficients.front().first) {
            return remainder;
        }
        auto next_it = remainder.find_term(working_term);
        if (next_it == remainder.coefficients.begin()) {
            return remainder;
        }
        --next_it;
        working_term = next_it->first;
    }
    return remainder;
}

