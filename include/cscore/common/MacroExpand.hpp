#pragma once

// Variadic macro expansion: CS_PASTE(f, a, b, c) expands to f(a) f(b) f(c).
// Supports up to 32 arguments.

#define CS_GET_MACRO(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, _17, \
                     _18, _19, _20, _21, _22, _23, _24, _25, _26, _27, _28, _29, _30, _31, _32, \
                     M, ...) M

#define CS_PASTE(f, ...)                                                                          \
    CS_GET_MACRO(__VA_ARGS__, CS_P32, CS_P31, CS_P30, CS_P29, CS_P28, CS_P27, CS_P26, CS_P25,     \
                 CS_P24, CS_P23, CS_P22, CS_P21, CS_P20, CS_P19, CS_P18, CS_P17, CS_P16, CS_P15,  \
                 CS_P14, CS_P13, CS_P12, CS_P11, CS_P10, CS_P9, CS_P8, CS_P7, CS_P6, CS_P5,       \
                 CS_P4, CS_P3, CS_P2, CS_P1)(f, __VA_ARGS__)

#define CS_P1(f, v0) f(v0)
#define CS_P2(f, v0, v1) CS_P1(f, v0) CS_P1(f, v1)
#define CS_P3(f, v0, v1, v2) CS_P1(f, v0) CS_P2(f, v1, v2)
#define CS_P4(f, v0, v1, v2, v3) CS_P1(f, v0) CS_P3(f, v1, v2, v3)
#define CS_P5(f, v0, v1, v2, v3, v4) CS_P1(f, v0) CS_P4(f, v1, v2, v3, v4)
#define CS_P6(f, v0, v1, v2, v3, v4, v5) CS_P1(f, v0) CS_P5(f, v1, v2, v3, v4, v5)
#define CS_P7(f, v0, v1, v2, v3, v4, v5, v6) CS_P1(f, v0) CS_P6(f, v1, v2, v3, v4, v5, v6)
#define CS_P8(f, v0, v1, v2, v3, v4, v5, v6, v7) CS_P1(f, v0) CS_P7(f, v1, v2, v3, v4, v5, v6, v7)
#define CS_P9(f, v0, v1, v2, v3, v4, v5, v6, v7, v8) \
    CS_P1(f, v0) CS_P8(f, v1, v2, v3, v4, v5, v6, v7, v8)
#define CS_P10(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9) \
    CS_P1(f, v0) CS_P9(f, v1, v2, v3, v4, v5, v6, v7, v8, v9)
#define CS_P11(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10) \
    CS_P1(f, v0) CS_P10(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10)
#define CS_P12(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11) \
    CS_P1(f, v0) CS_P11(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11)
#define CS_P13(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12) \
    CS_P1(f, v0) CS_P12(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12)
#define CS_P14(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13) \
    CS_P1(f, v0) CS_P13(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13)
#define CS_P15(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14) \
    CS_P1(f, v0) CS_P14(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14)
#define CS_P16(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15) \
    CS_P1(f, v0) CS_P15(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15)
#define CS_P17(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16) \
    CS_P1(f, v0) CS_P16(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16)
#define CS_P18(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17) \
    CS_P1(f, v0) CS_P17(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17)
#define CS_P19(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18)                                                                               \
    CS_P1(f, v0) CS_P18(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18)
#define CS_P20(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19)                                                                          \
    CS_P1(f, v0) CS_P19(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19)
#define CS_P21(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20)                                                                     \
    CS_P1(f, v0) CS_P20(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20)
#define CS_P22(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21)                                                                \
    CS_P1(f, v0) CS_P21(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21)
#define CS_P23(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22)                                                           \
    CS_P1(f, v0) CS_P22(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22)
#define CS_P24(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23)                                                      \
    CS_P1(f, v0) CS_P23(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23)
#define CS_P25(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24)                                                 \
    CS_P1(f, v0) CS_P24(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24)
#define CS_P26(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24, v25)                                            \
    CS_P1(f, v0) CS_P25(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24, v25)
#define CS_P27(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24, v25, v26)                                       \
    CS_P1(f, v0) CS_P26(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24, v25, v26)
#define CS_P28(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24, v25, v26, v27)                                  \
    CS_P1(f, v0) CS_P27(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27)
#define CS_P29(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28)                             \
    CS_P1(f, v0) CS_P28(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28)
#define CS_P30(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29)                        \
    CS_P1(f, v0) CS_P29(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29)
#define CS_P31(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30)                   \
    CS_P1(f, v0) CS_P30(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30)
#define CS_P32(f, v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, v17, \
               v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31)              \
    CS_P1(f, v0) CS_P31(f, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11, v12, v13, v14, v15, v16, \
                        v17, v18, v19, v20, v21, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31)
