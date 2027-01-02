#pragma once
#include "rig.hpp"
#if defined(_M_X64) && !defined(TRAIL_PORTABLE)
#include <emmintrin.h>
#endif
namespace trail {
// Shade the three colour channels together on x64. The packed
// texture, four bilinear taps, tone curve and final clamp are unchanged.
struct RasterRGB {
#if defined(_M_X64) && !defined(TRAIL_PORTABLE)
 __m128 value;
 static __m128 load(C c){
  __m128i b=_mm_unpacklo_epi8(_mm_cvtsi32_si128(int(c)),_mm_setzero_si128());
  return _mm_cvtepi32_ps(_mm_unpacklo_epi16(b,_mm_setzero_si128()));
 }
 static __m128 lerp(__m128 a,__m128 b,__m128 t){
  return _mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(b,a),t));
 }
 static RasterRGB filtered(C a,C b,C c,C d,float s,float t){
  auto first=load(a);
  if(((a^b)|(a^c)|(a^d))==0)return {first};
  auto u=_mm_set1_ps(s);
  return {lerp(lerp(first,load(b),u),lerp(load(c),load(d),u),_mm_set1_ps(t))};
 }
 void light(float key,float edge){
  // Texels are BGRA. Replicate the same luminance in each lane.
  auto z=_mm_mul_ps(value,_mm_set_ps(0,.28f,.57f,.15f));
  auto rg=_mm_add_ss(_mm_movehl_ps(z,z),_mm_shuffle_ps(z,z,0x55));
  auto y=_mm_add_ss(rg,z);
  auto vivid=lerp(_mm_shuffle_ps(y,y,0),value,_mm_set1_ps(1.172f));
  value=_mm_add_ps(_mm_mul_ps(vivid,_mm_set1_ps(key)),_mm_mul_ps(_mm_set_ps(0,8,8,11),_mm_set1_ps(edge)));
 }
 void eyes(){
  value=_mm_add_ps(_mm_mul_ps(_mm_sub_ps(value,_mm_set1_ps(22)),_mm_set1_ps(1.10f)),_mm_set1_ps(19));
 }
 C color()const{
  auto q=_mm_cvttps_epi32(_mm_add_ps(value,_mm_set1_ps(.5f)));
  auto half=_mm_packs_epi32(q,q);
  return C(_mm_cvtsi128_si32(_mm_packus_epi16(half,half)))|0xff000000u;
 }
#else
 Vec value;
 static RasterRGB filtered(C a,C b,C c,C d,float s,float t){
  return {mix(mix(vec(a),vec(b),s),mix(vec(c),vec(d),s),t)};
 }
 void light(float key,float edge){
  float luma=value.x*.28f+value.y*.57f+value.z*.15f;
  value=mix(Vec{luma,luma,luma},value,1.172f)*key+Vec{8,8,11}*edge;
 }
 void eyes(){value=(value-Vec{22,22,22})*1.10f+Vec{19,19,19};}
 C color()const{return value.color()|0xff000000u;}
#endif
};
}
