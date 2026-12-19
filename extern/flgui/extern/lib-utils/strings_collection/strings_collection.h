#pragma once

#include "packed_string.h"
#include "static_string_buf.h"
#include "string_with_buf.h"
#include "string_view_maybe_z.h"

// packed
using string2z = _packed_string<24, true>;
using string2 = _packed_string<24, false>;

// buffered
using string64z = _string_with_buf<64>;
using string256z = _string_with_buf<256>;
using wstring256z = _string_with_buf<256, wchar_t>;




