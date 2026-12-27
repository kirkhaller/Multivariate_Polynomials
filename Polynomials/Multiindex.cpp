//
// Created by Kirk Haller on 6/25/20.
//

#include <algorithm>
#include "Multiindex.h"
#include <numeric>
#include "../utilities/utilities.h"


void Multi_index::set_from_vector(const m_index_t &index_in) {
    m_dim = static_cast<int>(index_in.size());
    degree = 0;
    if (m_dim <= kInlineDim) {
        m_overflow.clear();
        for (int i = 0; i < m_dim; ++i) {
            if (index_in[i] < 0) {
                throw std::invalid_argument("Multi Indices must be non-negative.");
            }
            m_inline[i] = index_in[i];
            degree += index_in[i];
        }
    } else {
        m_overflow.resize(m_dim);
        for (int i = 0; i < m_dim; ++i) {
            if (index_in[i] < 0) {
                throw std::invalid_argument("Multi Indices must be non-negative.");
            }
            m_overflow[i] = index_in[i];
            degree += index_in[i];
        }
    }
}

Multi_index::Multi_index(std::string &str) {
    m_index_t parsed;
    if (!parse_multiindex_string(str, &parsed)) {
        throw std::invalid_argument("Invalid String: " + str);
    }

    set_from_vector(parsed);
}

Multi_index::Multi_index(const m_index_t &index_in) {
    set_from_vector(index_in);
}

Multi_index::Multi_index(int dimension, int index) {
    if (dimension <= index || index < 0) {
        throw std::out_of_range("Index out of bounds.");
    }

    m_dim = dimension;
    degree = 1;
    if (m_dim <= kInlineDim) {
        m_inline.fill(0);
        m_inline[index] = 1;
    } else {
        m_overflow.assign(static_cast<size_t>(m_dim), 0);
        m_overflow[index] = 1;
    }
}

std::string Multi_index::description() const {

    std::string string_out = "(";
    for (int index = 0; index < dimension() - 1; index++) {
        string_out += std::to_string(get_value(index));
        string_out += ", ";
    }

    string_out += std::to_string(get_value(dimension() - 1)) + ")";

    return string_out;
}

Multi_index Multi_index::operator+(const Multi_index &rhs) const {
    if (dimension() != rhs.dimension()) {
        throw std::invalid_argument("Mismatched Multi_index dimensions.");
    }
    Multi_index out;
    out.m_dim = m_dim;
    out.degree = degree + rhs.degree;
    if (m_dim <= kInlineDim) {
        for (int dim = 0; dim < m_dim; ++dim) {
            out.m_inline[dim] = m_inline[dim] + rhs.m_inline[dim];
        }
    } else {
        out.m_overflow.resize(static_cast<size_t>(m_dim));
        for (int dim = 0; dim < m_dim; ++dim) {
            out.m_overflow[dim] = m_overflow[dim] + rhs.m_overflow[dim];
        }
    }

    return out;
}

Multi_index Multi_index::operator-(const Multi_index &rhs) const {
    if (dimension() != rhs.dimension()) {
        throw std::invalid_argument("Mismatched Multi_index dimensions.");
    }
    Multi_index out;
    out.m_dim = m_dim;
    out.degree = degree - rhs.degree;
    if (m_dim <= kInlineDim) {
        for (int dim = 0; dim < m_dim; ++dim) {
            int val = m_inline[dim] - rhs.m_inline[dim];
            if (val < 0)
                throw std::range_error("don't allow negative multi_indexes.");
            out.m_inline[dim] = val;
        }
    } else {
        out.m_overflow.resize(static_cast<size_t>(m_dim));
        for (int dim = 0; dim < m_dim; ++dim) {
            int val = m_overflow[dim] - rhs.m_overflow[dim];
            if (val < 0)
                throw std::range_error("don't allow negative multi_indexes.");
            out.m_overflow[dim] = val;
        }
    }

    return out;
}

Multi_index Multi_index::least_common_multiple(const Multi_index &other) const {
    Multi_index out;
    out.m_dim = m_dim;
    out.degree = 0;
    if (m_dim <= kInlineDim) {
        for (int index = 0; index < m_dim; ++index) {
            int val = std::max(other.m_inline[index], m_inline[index]);
            out.m_inline[index] = val;
            out.degree += val;
        }
    } else {
        out.m_overflow.resize(static_cast<size_t>(m_dim));
        for (int index = 0; index < m_dim; ++index) {
            int val = std::max(other.m_overflow[index], m_overflow[index]);
            out.m_overflow[index] = val;
            out.degree += val;
        }
    }
    return out;
}

bool Multi_index::divides(const Multi_index &other) const {
    for (int index = 0; index < dimension(); index++) {
        if (get_value(index) > other.get_value(index)) {
            return false;
        }
    }
    return true;
}


void compute_index_values_to_degree(unsigned long degree, unsigned long dimension, m_index_t &index,
                                    std::vector<m_index_t > &indices_out) {
    std::vector<m_index_t > new_indices;
    for (int count = 0; count < degree; count++) {
        m_index_t new_index(index);
        new_index.push_back(count);
        new_indices.push_back(new_index);
    }
    index.push_back(static_cast<int &&>(degree));
    new_indices.push_back(index);

    if (dimension > 1) {
        for (auto &working_index: new_indices) {
            compute_index_values_to_degree(degree - working_index.back(), dimension - 1,
                                           working_index, indices_out);
        }
    } else {
        indices_out.reserve(indices_out.size() + new_indices.size());
        indices_out.insert(indices_out.end(), new_indices.begin(), new_indices.end());
    }

}

std::vector<Multi_index> compute_exponents_to_degree(unsigned long degree, unsigned long dimension, bool homogeneous) {
    assert(dimension > 0);
    std::vector<Multi_index> indices;
    std::vector<m_index_t > index_vectors;
    m_index_t working_index;
    working_index.reserve(dimension);

    unsigned long working_dimension = (homogeneous ? dimension - 1 : dimension);
    compute_index_values_to_degree(degree, working_dimension, working_index, index_vectors);

    if (homogeneous) {
        for (auto &index : index_vectors) {
            int index_degree = std::accumulate(index.begin(), index.end(), 0);
            assert(index_degree <= degree);
            index.push_back(static_cast<int &&>(degree - index_degree));
        }
    }

    for (auto &index: index_vectors) {
        Multi_index new_index(index);
        indices.push_back(new_index);
    }

    return indices;
}
