/*!
 * @file point-2d.h
 * @brief 2次元の座標、ベクトル、長方形
 */

#pragma once

#include "system/h-type.h"
#include <algorithm>
#include <concepts>
#include <cstdlib>
#include <iterator>
#include <numeric>
#include <ranges>
#include <type_traits>

/**
 * @brief 2次元平面上のベクトルを表すクラス
 * @details このテンプレートで符号なしの型を宣言しないこと。
 */
template <typename T>
struct Vector2D {
    T y{};
    T x{};
    constexpr Vector2D(T y, T x)
        : y(y)
        , x(x)
    {
    }

    constexpr Vector2D &operator+=(const Vector2D &other)
    {
        this->y += other.y;
        this->x += other.x;
        return *this;
    }

    constexpr Vector2D &operator*=(T scalar)
    {
        this->y *= scalar;
        this->x *= scalar;
        return *this;
    }

    /*!
     * @brief 反転したベクトルを生成する
     * @return 反転ベクトル
     */
    constexpr Vector2D inverted() const
    {
        return Vector2D(-this->y, -this->x);
    }
};

/**
 * @brief 2次元平面上の座標を表すクラス
 * @details このテンプレートで符号なしの型を宣言しないこと。
 */
template <typename T>
struct Point2D {
    T y{};
    T x{};

    constexpr Point2D() = default;

    constexpr Point2D(T y, T x)
        : y(y)
        , x(x)
    {
    }

    /*!
     * @brief 2点間の中点を求める
     * @param p1 点1
     * @param p2 点2
     * @return 点1と点2の中点
     * @note Tが整数型で結果が整数にならない場合、p1側に丸められる
     */
    static constexpr Point2D midpoint(const Point2D &p1, const Point2D &p2)
    {
        return Point2D(std::midpoint(p1.y, p2.y), std::midpoint(p1.x, p2.x));
    }

    constexpr Point2D &operator+=(const Vector2D<T> &vector)
    {
        this->y += vector.y;
        this->x += vector.x;
        return *this;
    }

    // 座標同士の加算は意味がないので明示的に削除しておく
    constexpr Point2D &operator+=(const Point2D &other) = delete;

    // 座標同士の減算の結果はVector2Dであり、自身から座標を引くことには意味がないので明示的に削除しておく
    constexpr Point2D &operator-=(const Point2D &other) = delete;

    /*!
     * @brief 始点から終点への直線上で、現在位置の次の座標を返す
     * @param from 直線の始点
     * @param to 直線の終点
     * @return 現在位置の次に通る座標。始点と終点が同じなら現在位置
     * @details
     * 射撃と投擲が、弾を1歩進めるために使う。
     * 始点と終点が同じときは、方向が無いので直ちに現在位置を返す。幅が0のまま主軸で割らない。
     * 現在位置は、始点から終点への経路上にあるものとして扱う。経路上にあるかは調べない。
     * 進める量は、始点から現在位置までのチェビシェフ距離に1を足した歩数である。
     * チェビシェフ距離は、Yの差の絶対値とXの差の絶対値のうち大きい方である。
     * 戻り値は現在位置へ1マス足した点ではない。始点からその歩数だけ進んだ点を、始点から計算し直す。
     * 始点から終点までの幅が大きい軸を主軸、小さい軸を従軸とする。幅が同じときはXを主軸とする。
     * 主軸は毎歩進む。終点がその軸で始点より小さいときは始点から歩数を引き、そうでないときは足す。
     * 従軸は、歩数に応じてときどき進む。移動量は次の式で、割り算は0へ向かって切り捨てる。
     * (歩数 * 従軸の幅 + (主軸の幅 - 1) / 2) / 主軸の幅
     * 従軸の符号の付け方は主軸と同じである。
     */
    constexpr Point2D calc_next_on_line(const Point2D &from, const Point2D &to) const
    {
        if (from == to) {
            return *this;
        }

        const auto traveled_y = std::abs(this->y - from.y);
        const auto traveled_x = std::abs(this->x - from.x);
        auto dist = (traveled_y > traveled_x) ? traveled_y : traveled_x;
        dist++;

        const auto dy = std::abs(to.y - from.y);
        const auto dx = std::abs(to.x - from.x);

        if (dy > dx) {
            const auto shift = (dist * dx + (dy - 1) / 2) / dy;
            const auto next_y = (to.y < from.y) ? (from.y - dist) : (from.y + dist);
            const auto next_x = (to.x < from.x) ? (from.x - shift) : (from.x + shift);
            return { next_y, next_x };
        }

        const auto shift = (dist * dy + (dx - 1) / 2) / dx;
        const auto next_y = (to.y < from.y) ? (from.y - shift) : (from.y + shift);
        const auto next_x = (to.x < from.x) ? (from.x - dist) : (from.x + dist);
        return { next_y, next_x };
    }
};

template <typename T>
constexpr bool operator==(const Point2D<T> &point1, const Point2D<T> &point2)
{
    return (point1.y == point2.y) && (point1.x == point2.x);
}

template <typename T>
constexpr bool operator!=(const Point2D<T> &point1, const Point2D<T> &point2)
{
    return !(point1 == point2);
}

template <typename T>
constexpr bool operator==(const Vector2D<T> &vector1, const Vector2D<T> &vector2)
{
    return (vector1.y == vector2.y) && (vector1.x == vector2.x);
}

template <typename T>
constexpr bool operator!=(const Vector2D<T> &vector1, const Vector2D<T> &vector2)
{
    return !(vector1 == vector2);
}

template <typename T>
constexpr Point2D<T> operator+(const Point2D<T> &point, const Vector2D<T> &vector)
{
    auto result = point;
    result += vector;
    return result;
}

template <typename T>
constexpr Point2D<T> operator-(const Point2D<T> &point, const Vector2D<T> &vector)
{
    auto result = point;
    result += vector.inverted();
    return result;
}

template <typename T>
constexpr Point2D<T> operator+(const Vector2D<T> &vector, const Point2D<T> &point)
{
    return operator+(point, vector);
}

template <typename T>
constexpr Vector2D<T> operator-(const Point2D<T> &point1, const Point2D<T> &point2)
{
    return { point1.y - point2.y, point1.x - point2.x };
}

template <typename T>
constexpr Vector2D<T> operator+(const Vector2D<T> &vector1, const Vector2D<T> &vector2)
{
    auto result = vector1;
    result += vector2;
    return result;
}

template <typename T>
constexpr Vector2D<T> operator*(const Vector2D<T> &vector, T scalar)
{
    auto result = vector;
    result *= scalar;
    return result;
}

// 座標同士の加算は意味がないので明示的に削除しておく
template <typename T>
constexpr Point2D<T> operator+(const Point2D<T> &, const Point2D<T> &) = delete;

/**
 * @brief 長方形を表すクラス (左上/右下の座標を所有する)
 */
template <std::integral T>
struct Rectangle2D {
    Point2D<T> top_left;
    Point2D<T> bottom_right;

    constexpr Rectangle2D() = default;

    constexpr Rectangle2D(T y1, T x1, T y2, T x2)
        : top_left(std::min<T>(y1, y2), std::min<T>(x1, x2))
        , bottom_right(std::max<T>(y1, y2), std::max<T>(x1, x2))
    {
    }

    constexpr Rectangle2D(const Point2D<T> &pos1, const Point2D<T> &pos2)
        : Rectangle2D(pos1.y, pos1.x, pos2.y, pos2.x)
    {
    }

    constexpr Rectangle2D(const Point2D<T> &center, const Vector2D<T> &vec)
        : Rectangle2D(center + vec, center + vec.inverted())
    {
    }

    constexpr T width() const
    {
        return this->bottom_right.x - this->top_left.x + 1;
    }

    constexpr T height() const
    {
        return this->bottom_right.y - this->top_left.y + 1;
    }

    constexpr Point2D<T> center() const
    {
        return Point2D<T>::midpoint(this->top_left, this->bottom_right);
    }

    constexpr Rectangle2D resized(T margin) const
    {
        const Vector2D<T> vec(margin, margin);
        return { this->top_left + vec.inverted(), this->bottom_right + vec };
    }

    template <std::invocable<Point2D<T>> F>
    void each_edge(F &&f) const
    {
        for (auto x = this->top_left.x; x <= this->bottom_right.x; ++x) {
            f(Point2D<T>(top_left.y, x));
            f(Point2D<T>(bottom_right.y, x));
        }
        for (auto y = this->top_left.y + 1; y <= this->bottom_right.y - 1; ++y) {
            f(Point2D<T>(y, top_left.x));
            f(Point2D<T>(y, bottom_right.x));
        }
    }

    /// @brief 長方形内の座標を走査するイテレータ
    class iterator {
    public:
        using difference_type = T;
        using value_type = Point2D<T>;
        using iterator_concept = std::input_iterator_tag;

        constexpr iterator() noexcept = default;

        constexpr iterator(const Rectangle2D &rect, const value_type &pos_cur) noexcept
            : pos_top_left(rect.top_left)
            , pos_bottom_right(rect.bottom_right)
            , pos_cur(pos_cur)
        {
        }

        constexpr value_type operator*() const noexcept
        {
            return this->pos_cur;
        }

        constexpr iterator &operator++() noexcept
        {
            if (this->pos_cur.x < this->pos_bottom_right.x) {
                ++(this->pos_cur.x);
            } else {
                this->pos_cur.x = this->pos_top_left.x;
                ++(this->pos_cur.y);
            }
            return *this;
        }

        constexpr iterator operator++(int) noexcept
        {
            auto old = *this;
            ++*this;
            return old;
        }

        constexpr bool operator==(const iterator &other) const noexcept
        {
            return this->pos_cur == other.pos_cur;
        }

    private:
        value_type pos_top_left;
        value_type pos_bottom_right;
        value_type pos_cur;
    };

    using const_iterator = iterator;

    constexpr iterator begin() const noexcept
    {
        return iterator(*this, this->top_left);
    }

    constexpr iterator end() const noexcept
    {
        return iterator(*this, Point2D<T>(this->bottom_right.y + 1, this->top_left.x));
    }
};

namespace std::ranges {
template <typename T>
inline constexpr bool enable_view<Rectangle2D<T>> = true;
}

//! ゲームの平面マップ上の座標位置を表す構造体
using Pos2D = Point2D<POSITION>;

using Pos2DVec = Vector2D<POSITION>;

using Rect2D = Rectangle2D<POSITION>;
