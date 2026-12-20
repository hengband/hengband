/*!
 * @file abstract-flat-map-wrapper.h
 * @brief std::flat_map をラップする抽象クラス
 */

#pragma once

#include <cstddef>
#include <flat_map>

namespace util {

/*!
 * @brief std::flat_map をラップする抽象クラス
 *
 * @tparam K ラップする std::flat_map のキーの型
 * @tparam V ラップする std::flat_map の値の型
 */
template <typename K, typename V>
class AbstractFlatMapWrapper {
public:
    using Container = std::flat_map<K, V>;
    using Iterator = typename Container::iterator;
    using ConstIterator = typename Container::const_iterator;
    using ReverseIterator = typename Container::reverse_iterator;
    using ConstReverseIterator = typename Container::const_reverse_iterator;

    virtual ~AbstractFlatMapWrapper() = default;

    Iterator begin() noexcept
    {
        return this->get_inner_container().begin();
    }
    ConstIterator begin() const noexcept
    {
        return this->get_inner_container().begin();
    }
    Iterator end() noexcept
    {
        return this->get_inner_container().end();
    }
    ConstIterator end() const noexcept
    {
        return this->get_inner_container().end();
    }
    ConstIterator cbegin() const noexcept
    {
        return this->get_inner_container().cbegin();
    }
    ConstIterator cend() const noexcept
    {
        return this->get_inner_container().cend();
    }
    ReverseIterator rbegin() noexcept
    {
        return this->get_inner_container().rbegin();
    }
    ConstReverseIterator rbegin() const noexcept
    {
        return this->get_inner_container().rbegin();
    }
    ReverseIterator rend() noexcept
    {
        return this->get_inner_container().rend();
    }
    ConstReverseIterator rend() const noexcept
    {
        return this->get_inner_container().rend();
    }
    ConstReverseIterator crbegin() const noexcept
    {
        return this->get_inner_container().crbegin();
    }
    ConstReverseIterator crend() const noexcept
    {
        return this->get_inner_container().crend();
    }

    bool empty() const noexcept
    {
        return this->get_inner_container().empty();
    }
    size_t size() const noexcept
    {
        return this->get_inner_container().size();
    }
    bool contains(const K &key) const
    {
        return this->get_inner_container().contains(key);
    }

protected:
    virtual Container &get_inner_container() = 0;

    /*!
     * @brief 内部の std::flat_map を返す
     * @details 派生クラスが非const版を上書きすると、同じ名前の const 版は隠れる。
     * 派生クラスの const メソッドから呼べるよう、ここは protected にする。
     */
    const Container &get_inner_container() const
    {
        return static_cast<const Container &>(const_cast<AbstractFlatMapWrapper *>(this)->get_inner_container());
    }
};

}
