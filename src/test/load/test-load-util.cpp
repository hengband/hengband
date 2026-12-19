#include "load/load-util.h"
#include "test/save/scoped-save-io.h"
#include <doctest/doctest.h>
#include <ios>
#include <istream>
#include <streambuf>

namespace {
/*!
 * @brief 読み込みのエラーで例外を投げるストリームのバッファ (libstdc++ の std::filebuf と同じ)
 */
class ThrowingStreambuf : public std::streambuf {
protected:
    int_type underflow() override
    {
        throw std::ios_base::failure("read error");
    }
};
}

TEST_CASE("A read error thrown by the stream buffer sets the bad bit instead of escaping")
{
    ThrowingStreambuf buf;
    std::istream is(&buf);
    const auto restore_io = test::preserve_save_io();
    loading_savefile = &is;
    load_xor_byte = 0;
    v_check = x_check = 0;

    byte value = 0;
    CHECK_NOTHROW(value = sf_get());
    CHECK_EQ(value, 0xFF);
    CHECK_UNARY(is.bad());
}
