#ifndef BASE_MATH_H
#define BASE_MATH_H

/////////////////////
// NOTE: Vector Types

typedef union Vector2 Vector2;
union Vector2 {
  struct {f32 x, y;};
  struct {f32 u, v;};
  f32 data[2];
};

typedef union Vector3 Vector3;
union Vector3 {
  struct {f32 x, y, z;};
  struct {f32 r, g, b;};
  struct {Vector2 xy; f32 _z0;};
  struct {Vector2 rg; f32 _b0;};
  struct {f32 _x0; Vector2 yz;};
  struct {f32 _r0; Vector2 gb;};
  f32 data[3];
};

typedef union Vector4 Vector4;
union Vector4 {
  struct {f32 x, y, z, w;};
  struct {f32 r, g, b, a;};
  struct {Vector2 xy; Vector2 zw;};
  struct {Vector2 rg; Vector2 ba;};
  struct {Vector3 xyz; f32 _w0;};
  struct {Vector3 rgb; f32 _a0;};
  f32 data[4];
};

typedef struct Vector2_S32 Vector2_S32;
struct Vector2_S32 {
  struct {s32 x, y;};
  s32 data[2];
};

typedef struct Vector3_S32 Vector3_S32;
struct Vector3_S32 {
  struct {s32 x, y, z;};
  struct {Vector2_S32 xy; s32 _z0;};
  struct {s32 _x0; Vector2_S32 yz;};
  s32 data[3];
};

typedef union Vector4_S32 Vector4_S32;
union Vector4_S32 {
  struct {s32 x, y, z, w;};
  struct {Vector2_S32 xy; Vector2_S32 zw;};
  struct {Vector3_S32 xyz; s32 _w0;};
  s32 data[4];
};

////////////////////
// NOTE: Range Types

typedef struct Range2 Range2;
union Range2 {
  struct {Vector2 min, max;};
  struct {Vector2 p0, p1;};
  struct {f32 x0, y0, x1, y1;};
  Vector2 data[2];
};

/////////////////////
// NOTE: Matrix Types

typedef struct Matrix4x4 Matrix4x4;
struct Matrix4x4 {
  f32 data[4][4];
};

///////////////////////////////
// NOTE: Scalar Math Operations

#define sqrt_f32(x)   sqrtf(x)
#define pow_f32(a, b) powf((a), (b))
#define floor_f32(x)  floorf(x)
#define ceil_f32(x)   ceilf(x)
#define round_f32(x)  roundf(x)
#define abs_f32(x)    absf(x)
#define sin_f32(x)    sinf(x)
#define cos_f32(x)    cosf(x)
#define tan_f32(x)    tanf(x)
#define to_radians(x) ((x)*(pi32/180.0f))
#define to_degrees(x) ((x)*(180.0f/pi32))

#define round_t(T, x) (T)((x) + 0.5f)
#define sign_t(T, x)  ((T)((x) > 0) - (T)((x) < 0))
#define abs_t(T, x)   (sign_t(T, x)*(x))

internal f32 lerp_f32(f32 a, f32 b, f32 t);

//////////////////////////
// NOTE: Vector Operations

#define v2(x, y) vector2_make((x), (y))

internal Vector2 vector2_zero(void);
internal Vector2 vector2_make(f32 x, f32 y);
internal Vector2 vector2_fill(f32 n);
internal Vector2 vector2_from_array(f32 *data);
internal Vector2 vector2_add(Vector2 a, Vector2 b);
internal Vector2 vector2_sub(Vector2 a, Vector2 b);
internal Vector2 vector2_mul(Vector2 a, Vector2 b);
internal Vector2 vector2_div(Vector2 a, Vector2 b);
internal Vector2 vector2_adds(Vector2 v, f32 s);
internal Vector2 vector2_subs(Vector2 v, f32 s);
internal Vector2 vector2_muls(Vector2 v, f32 s);
internal Vector2 vector2_divs(Vector2 v, f32 s);
internal Vector2 vector2_negate(Vector2 v);
internal Vector2 vector2_normalize(Vector2 v);
internal Vector2 vector2_rotate(Vector2 v, f32 angle);
internal Vector2 vector2_lerp(Vector2 a, Vector2 b, f32 t);
internal f32 vector2_dot(Vector2 a, Vector2 b);
internal f32 vector2_cross(Vector2 a, Vector2 b);
internal f32 vector2_norm2(Vector2 v);
internal f32 vector2_norm(Vector2 v);

#define v3(x, y, z) vector3_make((x), (y), (z))

internal Vector3 vector3_zero(void);
internal Vector3 vector3_make(f32 x, f32 y, f32 z);
internal Vector3 vector3_fill(f32 n);
internal Vector3 vector3_from_array(f32 *data);
internal Vector3 vector3_add(Vector3 a, Vector3 b);
internal Vector3 vector3_sub(Vector3 a, Vector3 b);
internal Vector3 vector3_mul(Vector3 a, Vector3 b);
internal Vector3 vector3_div(Vector3 a, Vector3 b);
internal Vector3 vector3_adds(Vector3 v, f32 s);
internal Vector3 vector3_subs(Vector3 v, f32 s);
internal Vector3 vector3_muls(Vector3 v, f32 s);
internal Vector3 vector3_divs(Vector3 v, f32 s);
internal Vector3 vector3_negate(Vector3 v);
internal Vector3 vector3_normalize(Vector3 v);
internal Vector3 vector3_lerp(Vector3 a, Vector3 b, f32 t);
internal Vector3 vector3_cross(Vector3 a, Vector3 b);
internal Vector3 vector3_crossn(Vector3 a, Vector3 b);
internal f32 vector3_dot(Vector3 a, Vector3 b);
internal f32 vector3_norm2(Vector3 v);
internal f32 vector3_norm(Vector3 v);

 #define v4(x, y, z, w) vector4_make((x), (y), (z), (w))

internal Vector4 vector4_zero(void);
internal Vector4 vector4_make(f32 x, f32 y, f32 z, f32 w);
internal Vector4 vector4_fill(f32 n);
internal Vector4 vector4_from_array(f32 *data);
internal Vector4 vector4_from_3(Vector3 v, f32 w);
internal Vector4 vector4_add(Vector4 a, Vector4 b);
internal Vector4 vector4_sub(Vector4 a, Vector4 b);
internal Vector4 vector4_mul(Vector4 a, Vector4 b);
internal Vector4 vector4_div(Vector4 a, Vector4 b);
internal Vector4 vector4_adds(Vector4 v, f32 s);
internal Vector4 vector4_subs(Vector4 v, f32 s);
internal Vector4 vector4_muls(Vector4 v, f32 s);
internal Vector4 vector4_divs(Vector4 v, f32 s);
internal Vector4 vector4_negate(Vector4 v);
internal Vector4 vector4_normalize(Vector4 v);
internal Vector4 vector4_lerp(Vector4 a, Vector4 b, f32 t);
internal f32 vector4_dot(Vector4 a, Vector4 b);
internal f32 vector4_norm2(Vector4 v);
internal f32 vector4_norm(Vector4 v);

/////////////////////////
// NOTE: Range Operations

internal Range2  range2_min_max(Vector2 min, Vector2 max);
internal Vector2 range2_dim(Range2 r);

//////////////////////////
// NOTE: Matrix Operations

// NOTE: all matrix operations treat the memory as row major.
internal Matrix4x4 matrix4x4_identity(void);
internal Matrix4x4 matrix4x4_translate(Vector3 v);
internal Matrix4x4 matrix4x4_scale(Vector3 v);
internal Matrix4x4 matrix4x4_rotate_x(f32 angle);
internal Matrix4x4 matrix4x4_rotate_y(f32 angle);
internal Matrix4x4 matrix4x4_rotate_z(f32 angle);
internal Matrix4x4 matrix4x4_ortho_rh(f32 left, f32 right, f32 bottom, f32 top, f32 near_z, f32 far_z);
internal Matrix4x4 matrix4x4_persp_rh(f32 fovy, f32 aspect_w_over_h, f32 near_z, f32 far_z);
internal Matrix4x4 matrix4x4_look_at_rh(Vector3 eye, Vector3 target, Vector3 up);
internal Matrix4x4 matrix4x4_look_rh(Vector3 eye, Vector3 dir, Vector3 up);
internal Matrix4x4 matrix4x4_mul(Matrix4x4 a, Matrix4x4 b);
internal Vector4 matrix4x4_mulv(Matrix4x4 m, Vector4 v);
internal Vector3 matrix4x4_mulv3(Matrix4x4 m, Vector3 v, f32 w);

#endif // BASE_MATH_H
