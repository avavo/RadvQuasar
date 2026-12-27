/* SPDX-License-Identifier: MIT */

#include "amdgfxregs.h"
#include "ac_nir.h"
#include "nir_builder.h"
#include "radv_nir.h"

struct xclipse_sample {
   nir_tex_instr *tex;
   nir_def *image;
   nir_def *sampler;
   nir_def *coord;
   unsigned dims;
};

enum xclipse_filter {
   XCLIPSE_VIEW_LOD = 1 << 0,
   XCLIPSE_REDUCTION = 1 << 1,
   XCLIPSE_FILTER_3D = 1 << 2,
};

static nir_def *
emit_texture(nir_builder *b, const struct xclipse_sample *sample, nir_texop op,
             nir_def *sampler, nir_def *coord, nir_def *lod, nir_def *offset)
{
   const unsigned sources = 1 + !!sampler + !!coord + !!lod + !!offset;
   nir_tex_instr *tex = nir_tex_instr_create(b->shader, sources);
   tex->op = op;
   tex->sampler_dim = sample->tex->sampler_dim;
   tex->is_array = sample->tex->is_array;
   /* Keep descriptor divergence on generated LOD queries. The gather-offset lowering can run
    * after descriptor lowering, where these handles may be non-uniform across lanes. */
   tex->texture_non_uniform = sample->tex->texture_non_uniform;
   tex->sampler_non_uniform = sample->tex->sampler_non_uniform;
   tex->coord_components = coord ? coord->num_components : 0;
   tex->dest_type = op == nir_texop_txs ? nir_type_int32 :
                    op == nir_texop_lod ? nir_type_float32 : sample->tex->dest_type;

   unsigned i = 0;
   tex->src[i++] = (nir_tex_src){.src_type = nir_tex_src_texture_handle, .src = nir_src_for_ssa(sample->image)};
   if (sampler)
      tex->src[i++] = (nir_tex_src){.src_type = nir_tex_src_sampler_handle, .src = nir_src_for_ssa(sampler)};
   if (coord)
      tex->src[i++] = (nir_tex_src){.src_type = nir_tex_src_coord, .src = nir_src_for_ssa(coord)};
   if (lod)
      tex->src[i++] = (nir_tex_src){.src_type = nir_tex_src_lod, .src = nir_src_for_ssa(lod)};
   if (offset)
      tex->src[i++] = (nir_tex_src){.src_type = nir_tex_src_offset, .src = nir_src_for_ssa(offset)};
   nir_def_init(&tex->instr, &tex->def, nir_tex_instr_dest_size(tex), nir_alu_type_get_type_size(tex->dest_type));
   nir_builder_instr_insert(b, &tex->instr);
   return &tex->def;
}

static nir_def *
source(nir_tex_instr *tex, nir_tex_src_type type)
{
   const int src = nir_tex_instr_src_index(tex, type);
   return src >= 0 ? tex->src[src].src.ssa : NULL;
}

static nir_def *
fixed_lod(nir_builder *b, nir_def *encoded)
{
   return nir_fmul_imm(b, nir_u2f32(b, encoded), 1.0f / 256);
}

static nir_def *
view_min_lod(nir_builder *b, nir_def *image, nir_def *first_level)
{
   nir_def *lo = nir_ushr_imm(b, nir_channel(b, image, 5), 27);
   nir_def *hi = nir_iand_imm(b, nir_channel(b, image, 6), 0x7f);
   nir_def *absolute = nir_ior(b, lo, nir_ishl_imm(b, hi, 5));
   return fixed_lod(b, nir_imax(b, nir_isub(b, absolute, nir_ishl_imm(b, first_level, 8)), nir_imm_int(b, 0)));
}

static nir_def *
sample_lambda(nir_builder *b, const struct xclipse_sample *sample, nir_def *sampler_bias)
{
   nir_tex_instr *tex = sample->tex;
   if (tex->op == nir_texop_txl)
      return nir_fadd(b, nir_f2f32(b, source(tex, nir_tex_src_lod)), sampler_bias);

   if (tex->op == nir_texop_txd) {
      nir_def *extent = ac_nir_image_size_from_descriptor(b, sample->image, nir_imm_int(b, 0),
                                                          tex->sampler_dim, tex->is_array, GFX11);
      extent = nir_u2f32(b, nir_trim_vector(b, extent, sample->dims));
      nir_def *dx = nir_fmul(b, nir_f2f32(b, source(tex, nir_tex_src_ddx)), extent);
      nir_def *dy = nir_fmul(b, nir_f2f32(b, source(tex, nir_tex_src_ddy)), extent);
      return nir_fadd(b, nir_fmul_imm(b, nir_flog2(b, nir_fmax(b, nir_fdot(b, dx, dx), nir_fdot(b, dy, dy))), 0.5f),
                      sampler_bias);
   }

   nir_def *lod = sampler_bias;
   if (nir_shader_supports_implicit_lod(b->shader)) {
      nir_def *coord = tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE ? sample->coord :
                       nir_trim_vector(b, sample->coord, sample->dims);
      lod = nir_channel(b, emit_texture(b, sample, nir_texop_lod, sample->sampler, coord, NULL, NULL), 1);
   }
   nir_def *bias = source(tex, nir_tex_src_bias);
   return bias ? nir_fadd(b, lod, nir_f2f32(b, bias)) : lod;
}

static bool
lower_special_view_lod(nir_builder *b, nir_tex_instr *tex, nir_def *image, nir_def *minimum)
{
   int min_index = nir_tex_instr_src_index(tex, nir_tex_src_min_lod);
   if (min_index >= 0) {
      minimum = nir_fmax(b, minimum, nir_f2f32(b, tex->src[min_index].src.ssa));
      nir_tex_instr_remove_src(tex, min_index);
   }

   if (tex->op == nir_texop_txl) {
      int index = nir_tex_instr_src_index(tex, nir_tex_src_lod);
      nir_def *lod = tex->src[index].src.ssa;
      nir_src_rewrite(&tex->src[index].src, nir_fmax(b, lod, nir_f2fN(b, minimum, lod->bit_size)));
      return true;
   }

   nir_def *sampler = source(tex, nir_tex_src_sampler_handle);
   nir_def *coord = source(tex, nir_tex_src_coord);
   const unsigned dims = tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE ? 2 :
                         glsl_get_sampler_dim_coordinate_components(tex->sampler_dim);
   const struct xclipse_sample sample = {tex, image, sampler, nir_f2f32(b, coord), dims};
   nir_def *extra;
   if (tex->op == nir_texop_txd) {
      nir_def *lambda = sample_lambda(b, &sample, nir_imm_float(b, 0));
      extra = nir_fmax(b, nir_fsub(b, minimum, lambda), nir_imm_float(b, 0));
      nir_def *scale = nir_fexp2(b, extra);
      for (unsigned i = 0; i < tex->num_srcs; i++) {
         if (tex->src[i].src_type == nir_tex_src_ddx || tex->src[i].src_type == nir_tex_src_ddy) {
            nir_def *grad = tex->src[i].src.ssa;
            nir_src_rewrite(&tex->src[i].src, nir_fmul(b, grad, nir_f2fN(b, scale, grad->bit_size)));
         }
      }
      return true;
   }

   if (!nir_shader_supports_implicit_lod(b->shader)) {
      int bias_index = nir_tex_instr_src_index(tex, nir_tex_src_bias);
      if (bias_index >= 0)
         nir_tex_instr_remove_src(tex, bias_index);
      tex->op = nir_texop_txl;
      nir_tex_instr_add_src(tex, nir_tex_src_lod, nir_fmax(b, minimum, nir_imm_float(b, 0)));
      return true;
   }

   nir_def *query_coord = tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE ? sample.coord :
                          nir_trim_vector(b, sample.coord, dims);
   nir_def *lambda = nir_channel(b, emit_texture(b, &sample, nir_texop_lod, sampler, query_coord, NULL, NULL), 1);
   int bias_index = nir_tex_instr_src_index(tex, nir_tex_src_bias);
   nir_def *bias = bias_index >= 0 ? nir_f2f32(b, tex->src[bias_index].src.ssa) : nir_imm_float(b, 0);
   extra = nir_fmax(b, nir_fsub(b, minimum, nir_fadd(b, lambda, bias)), nir_imm_float(b, 0));
   nir_def *new_bias = nir_fadd(b, bias, extra);
   if (bias_index >= 0) {
      nir_def *old = tex->src[bias_index].src.ssa;
      nir_src_rewrite(&tex->src[bias_index].src, nir_f2fN(b, new_bias, old->bit_size));
   } else {
      tex->op = nir_texop_txb;
      nir_tex_instr_add_src(tex, nir_tex_src_bias, new_bias);
   }
   return true;
}

static nir_def *
combine_taps(nir_builder *b, nir_alu_type type, nir_def *mode, nir_def *a, nir_def *c, nir_def *weight)
{
   nir_def *minimum, *maximum, *average = a;
   switch (nir_alu_type_get_base_type(type)) {
   case nir_type_int:
      minimum = nir_imin(b, a, c);
      maximum = nir_imax(b, a, c);
      break;
   case nir_type_uint:
      minimum = nir_umin(b, a, c);
      maximum = nir_umax(b, a, c);
      break;
   default:
      minimum = nir_fmin(b, a, c);
      maximum = nir_fmax(b, a, c);
      average = nir_fadd(b, a, nir_fmul(b, nir_fsub(b, c, a), nir_f2fN(b, weight, a->bit_size)));
      break;
   }
   nir_def *reduced = nir_bcsel(b, nir_ieq_imm(b, mode, V_008F30_SQ_IMG_FILTER_MODE_MIN), minimum, maximum);
   nir_def *combined = nir_bcsel(b, nir_ieq_imm(b, mode, V_008F30_SQ_IMG_FILTER_MODE_BLEND), average, reduced);
   combined = nir_bcsel(b, nir_fge_imm(b, weight, 1), c, combined);
   return nir_bcsel(b, nir_fgt_imm(b, weight, 0), combined, a);
}

static nir_def *
sample_level(nir_builder *b, const struct xclipse_sample *sample, nir_def *sampler, nir_def *level,
             nir_def *xy_linear, nir_def *z_linear, nir_def *mode)
{
   nir_def *size = ac_nir_image_size_from_descriptor(b, sample->image, level,
                                                     sample->tex->sampler_dim, sample->tex->is_array, GFX11);
   nir_def *base[3], *weight[3], *inverse_size[3];
   nir_def *offset = source(sample->tex, nir_tex_src_offset);
   nir_def *normalized = nir_ieq_imm(b, nir_iand_imm(b, nir_channel(b, sampler, 0),
                                                       S_008F30_FORCE_UNNORMALIZED(1)), 0);
   for (unsigned i = 0; i < sample->dims; i++) {
      nir_def *extent = nir_i2f32(b, nir_channel(b, size, i));
      nir_def *coord = nir_channel(b, sample->coord, i);
      if (sample->tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE)
         coord = nir_fadd_imm(b, coord, -1.0f);
      nir_def *pixel = nir_bcsel(b, normalized, nir_fmul(b, coord, extent), coord);
      if (offset)
         pixel = nir_fadd(b, pixel, nir_i2f32(b, nir_channel(b, offset, i)));
      nir_def *linear = i < 2 ? xy_linear : z_linear;
      nir_def *position = nir_bcsel(b, linear, nir_fadd_imm(b, pixel, -0.5f), pixel);
      base[i] = nir_ffloor(b, position);
      weight[i] = nir_bcsel(b, linear, nir_ffract(b, position), nir_imm_float(b, 0));
      /* The reduction footprint uses the hardware's eight subtexel bits.
       * A tap rounded to zero must not participate in min/max. */
      nir_def *quantized = nir_fmul_imm(b, nir_fround_even(b, nir_fmul_imm(b, weight[i], 256)), 1.0f / 256);
      weight[i] = nir_bcsel(b, nir_ieq_imm(b, mode, V_008F30_SQ_IMG_FILTER_MODE_BLEND), weight[i], quantized);
      inverse_size[i] = nir_frcp(b, extent);
   }

   if (sample->tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE) {
      /* Gather lets the texture unit select adjacent cube faces at seams. */
      nir_def *word3 = nir_channel(b, sample->image, 3);
      nir_def *base_level = nir_ubfe_imm(b, word3, 12, 4);
      nir_def *absolute_level = nir_iadd(b, base_level, level);
      nir_def *new_word3 = nir_bitfield_insert(b, word3, absolute_level, nir_imm_int(b, 12), nir_imm_int(b, 4));
      nir_def *image = nir_vector_insert_imm(b, sample->image, new_word3, 3);
      nir_def *sampler_word0 = nir_iand_imm(b, nir_channel(b, sampler, 0), C_008F30_TRUNC_COORD);
      nir_def *gather_sampler = nir_vector_insert_imm(b, sampler, sampler_word0, 0);
      nir_def *components[4][4];
      for (unsigned c = 0; c < sample->tex->def.num_components; c++) {
         nir_tex_instr *gather = nir_tex_instr_create(b->shader, 3);
         gather->op = nir_texop_tg4;
         gather->sampler_dim = GLSL_SAMPLER_DIM_CUBE;
         gather->is_array = sample->tex->is_array;
         gather->texture_non_uniform = sample->tex->texture_non_uniform;
         gather->sampler_non_uniform = sample->tex->sampler_non_uniform;
         gather->dest_type = sample->tex->dest_type;
         gather->component = c;
         gather->coord_components = sample->coord->num_components;
         gather->src[0] = (nir_tex_src){.src_type = nir_tex_src_coord, .src = nir_src_for_ssa(sample->coord)};
         gather->src[1] = (nir_tex_src){.src_type = nir_tex_src_texture_handle, .src = nir_src_for_ssa(image)};
         gather->src[2] = (nir_tex_src){.src_type = nir_tex_src_sampler_handle, .src = nir_src_for_ssa(gather_sampler)};
         nir_def_init(&gather->instr, &gather->def, 4, sample->tex->def.bit_size);
         nir_builder_instr_insert(b, &gather->instr);
         components[0][c] = nir_channel(b, &gather->def, 3);
         components[1][c] = nir_channel(b, &gather->def, 2);
         components[2][c] = nir_channel(b, &gather->def, 0);
         components[3][c] = nir_channel(b, &gather->def, 1);
      }
      nir_def *corners[4];
      for (unsigned i = 0; i < 4; i++)
         corners[i] = nir_vec(b, components[i], sample->tex->def.num_components);
      nir_def *xweight = nir_fmul_imm(b, nir_fround_even(b, nir_fmul_imm(b, weight[0], 256)), 1.0f / 256);
      nir_def *yweight = nir_fmul_imm(b, nir_fround_even(b, nir_fmul_imm(b, weight[1], 256)), 1.0f / 256);
      nir_def *top = combine_taps(b, sample->tex->dest_type, mode, corners[0], corners[1], xweight);
      nir_def *bottom = combine_taps(b, sample->tex->dest_type, mode, corners[2], corners[3], xweight);
      return combine_taps(b, sample->tex->dest_type, mode, top, bottom, yweight);
   }

   nir_def *taps[8];
   for (unsigned tap = 0; tap < (1u << sample->dims); tap++) {
      nir_def *coords[4];
      for (unsigned i = 0; i < sample->dims; i++) {
         nir_def *center = nir_fadd_imm(b, base[i], (tap & (1u << i)) ? 1.5f : 0.5f);
         coords[i] = nir_bcsel(b, normalized, nir_fmul(b, center, inverse_size[i]), center);
         if (sample->tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE)
            coords[i] = nir_fadd_imm(b, coords[i], 1.0f);
      }
      if (sample->tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE || sample->tex->is_array)
         coords[sample->dims] = nir_channel(b, sample->coord, sample->dims);
      const unsigned coord_count = sample->dims +
         (sample->tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE || sample->tex->is_array);
      taps[tap] = emit_texture(b, sample, nir_texop_txl, sampler,
                              nir_vec(b, coords, coord_count), nir_i2f32(b, level), NULL);
   }

   for (unsigned axis = 0; axis < sample->dims; axis++) {
      const unsigned count = 1u << (sample->dims - axis - 1);
      for (unsigned i = 0; i < count; i++)
         taps[i] = combine_taps(b, sample->tex->dest_type, mode, taps[2 * i], taps[2 * i + 1], weight[axis]);
   }
   return taps[0];
}

static bool
lower_sampling(nir_builder *b, nir_tex_instr *tex, void *data)
{
   const unsigned features = *(const unsigned *)data;
   if (tex->is_sparse || tex->texture_non_uniform || tex->sampler_non_uniform)
      return false;

   const bool regular_dim = tex->sampler_dim == GLSL_SAMPLER_DIM_1D ||
                            tex->sampler_dim == GLSL_SAMPLER_DIM_2D ||
                            tex->sampler_dim == GLSL_SAMPLER_DIM_3D ||
                            tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE;
   if (tex->op == nir_texop_tg4) {
      if (!(features & XCLIPSE_VIEW_LOD) || !regular_dim ||
          (tex->is_gather_implicit_lod && !source(tex, nir_tex_src_lod)))
         return false;
   } else if (tex->is_shadow || !regular_dim) {
      if (!(features & XCLIPSE_VIEW_LOD) ||
          (tex->op != nir_texop_txl && tex->op != nir_texop_tex && tex->op != nir_texop_txb &&
           tex->op != nir_texop_txd) ||
          (!regular_dim && tex->sampler_dim != GLSL_SAMPLER_DIM_CUBE) ||
          (tex->op == nir_texop_txl && nir_tex_instr_src_index(tex, nir_tex_src_lod) < 0) ||
          !source(tex, nir_tex_src_sampler_handle) || !source(tex, nir_tex_src_coord) ||
          (tex->op == nir_texop_txd &&
           (!source(tex, nir_tex_src_ddx) || !source(tex, nir_tex_src_ddy))))
         return false;
   } else if (tex->op != nir_texop_txf && tex->op != nir_texop_tex && tex->op != nir_texop_txb &&
              tex->op != nir_texop_txl && tex->op != nir_texop_txd) {
      return false;
   }
   if (tex->op == nir_texop_txf && (!(features & XCLIPSE_VIEW_LOD) || !source(tex, nir_tex_src_lod)))
      return false;
   if (regular_dim && !tex->is_shadow && tex->op != nir_texop_txf &&
       (!source(tex, nir_tex_src_sampler_handle) || !source(tex, nir_tex_src_coord)))
      return false;

   nir_def *image = source(tex, nir_tex_src_texture_handle);
   if (!image || image->num_components != 8)
      return false;

   b->cursor = nir_before_instr(&tex->instr);
   nir_def *first = nir_ubfe_imm(b, nir_channel(b, image, 3), 12, 4);
   nir_def *minimum = (features & XCLIPSE_VIEW_LOD) ? view_min_lod(b, image, first) : nir_imm_float(b, 0);
   if (tex->op == nir_texop_tg4) {
      nir_def *lod = source(tex, nir_tex_src_lod);
      nir_def *level = lod ? nir_iadd_imm(b, nir_f2i32(b, nir_fceil(b, nir_fadd_imm(b, nir_f2f32(b, lod), 0.5f))), -1) :
                             nir_imm_int(b, 0);
      nir_def *invalid = nir_ilt(b, level, nir_f2i32(b, nir_ffloor(b, minimum)));
      b->cursor = nir_after_instr(&tex->instr);
      nir_def *result = nir_bcsel(b, invalid, nir_imm_zero(b, tex->def.num_components, tex->def.bit_size), &tex->def);
      nir_def_rewrite_uses_after(&tex->def, result);
      return true;
   }
   if (tex->is_shadow || !regular_dim) {
      return lower_special_view_lod(b, tex, image, minimum);
   }
   if (tex->op == nir_texop_txf && (features & XCLIPSE_VIEW_LOD)) {
      nir_def *level = source(tex, nir_tex_src_lod);
      nir_def *invalid = nir_ilt(b, nir_i2i32(b, level), nir_f2i32(b, minimum));
      b->cursor = nir_after_instr(&tex->instr);
      nir_def *result = nir_bcsel(b, invalid, nir_imm_zero(b, tex->def.num_components, tex->def.bit_size), &tex->def);
      nir_def_rewrite_uses_after(&tex->def, result);
      return true;
   }

   if (tex->op != nir_texop_tex && tex->op != nir_texop_txb && tex->op != nir_texop_txl && tex->op != nir_texop_txd)
      return false;
   nir_def *sampler = source(tex, nir_tex_src_sampler_handle);
   nir_def *coord = source(tex, nir_tex_src_coord);
   if (!sampler || !coord || sampler->num_components != 4)
      return false;

   const bool filter3d = (features & XCLIPSE_FILTER_3D) && tex->sampler_dim == GLSL_SAMPLER_DIM_3D;
   const bool can_filter = (features & XCLIPSE_REDUCTION) || filter3d;
   const struct xclipse_sample sample = {
      tex, image, sampler, nir_f2f32(b, coord),
      tex->sampler_dim == GLSL_SAMPLER_DIM_CUBE ? 2 : glsl_get_sampler_dim_coordinate_components(tex->sampler_dim),
   };
   nir_def *s0 = nir_channel(b, sampler, 0);
   nir_def *s1 = nir_channel(b, sampler, 1);
   nir_def *s2 = nir_channel(b, sampler, 2);
   nir_def *mode = nir_ubfe_imm(b, s0, 29, 2);
   nir_def *normalized = nir_ieq_imm(b, nir_iand_imm(b, s0, S_008F30_FORCE_UNNORMALIZED(1)), 0);
   nir_def *bias = nir_fmul_imm(b, nir_i2f32(b, nir_ibfe_imm(b, s2, 0, 14)), 1.0f / 256);
   nir_def *raw_lod = sample_lambda(b, &sample, bias);
   nir_def *s_min = fixed_lod(b, nir_ubfe_imm(b, s1, 0, 12));
   nir_def *s_max = fixed_lod(b, nir_ubfe_imm(b, s1, 12, 12));
   nir_def *lod = nir_fmax(b, nir_fmin(b, nir_fmax(b, raw_lod, s_min), s_max), minimum);
   nir_def *spirv_min = source(tex, nir_tex_src_min_lod);
   if (spirv_min)
      lod = nir_fmax(b, lod, nir_f2f32(b, spirv_min));

   nir_def *linear_xy = nir_bcsel(b, nir_fle_imm(b, lod, 0.0f), nir_ubfe_imm(b, s2, 20, 2),
                                 nir_ubfe_imm(b, s2, 22, 2));
   /* Vulkan's min/mag filters apply to all spatial axes. RADV leaves the
    * legacy Z_FILTER field at NONE when building the sampler descriptor. */
   nir_def *linear_filter = nir_ine_imm(b, nir_iand_imm(b, linear_xy, 1), 0);
   nir_def *linear_z = linear_filter;
   nir_def *reduce = (features & XCLIPSE_REDUCTION) ? nir_ine_imm(b, mode, 0) : nir_imm_false(b);
   /* Point-filtered 3D samples need one texel, so keep them on the native path. */
   nir_def *software_filter = nir_ior(b, reduce, filter3d ? linear_filter : nir_imm_false(b));
   nir_def *view_clamp = (features & XCLIPSE_VIEW_LOD) ?
      nir_iand(b, nir_fgt_imm(b, minimum, 0), nir_flt(b, raw_lod, minimum)) : nir_imm_false(b);
   if ((features & XCLIPSE_VIEW_LOD) && spirv_min)
      view_clamp = nir_ior(b, view_clamp, nir_flt(b, raw_lod, nir_f2f32(b, spirv_min)));

   nir_def *needs_software = nir_ior(b, software_filter, nir_iand(b, normalized, view_clamp));
   /* Keep the original implicit sample quad-uniform and preserve it for lanes
    * that don't need any correction. The explicit samples below can diverge. */
   nir_def *old_result = nir_undef(b, tex->def.num_components, tex->def.bit_size);
   nir_def_rewrite_uses(&tex->def, old_result);
   nir_if *use_native = nir_push_if(b, nir_inot(b, nir_vote_all(b, 1, needs_software)));
   nir_instr_remove(&tex->instr);
   nir_builder_instr_insert(b, &tex->instr);
   nir_push_else(b, use_native);
   nir_def *no_sample = nir_undef(b, tex->def.num_components, tex->def.bit_size);
   nir_pop_if(b, use_native);
   nir_def *native = nir_if_phi(b, &tex->def, no_sample);
   nir_if *use_software = nir_push_if(b, needs_software);
   nir_def *sampler_no_bias = nir_vec4(b, s0, nir_imm_int(b, S_008F34_MAX_LOD_GFX6(0xfff)),
                                     nir_iand_imm(b, s2, C_008F38_LOD_BIAS & C_008F38_LOD_BIAS_SEC),
                                     nir_channel(b, sampler, 3));
   nir_def *last = nir_isub(b, nir_ubfe_imm(b, nir_channel(b, image, 3), 16, 4), first);
   lod = nir_fmin(b, nir_fmax(b, lod, nir_imm_float(b, 0)), nir_i2f32(b, last));
   nir_def *software;
   if (can_filter) {
      nir_if *use_taps = nir_push_if(b, software_filter);
      nir_def *point_sampler = nir_vec4(b, nir_iand_imm(b, s0, C_008F30_FILTER_MODE),
          nir_channel(b, sampler_no_bias, 1),
          nir_ior_imm(b, nir_iand_imm(b, nir_channel(b, sampler_no_bias, 2),
             C_008F38_XY_MAG_FILTER & C_008F38_XY_MIN_FILTER & C_008F38_Z_FILTER & C_008F38_MIP_FILTER),
             S_008F38_Z_FILTER(V_008F38_SQ_TEX_Z_FILTER_POINT) | S_008F38_MIP_FILTER(V_008F38_SQ_TEX_MIP_FILTER_POINT)),
          nir_channel(b, sampler, 3));
      nir_def *linear_mip = nir_ieq_imm(b, nir_ubfe_imm(b, s2, 26, 2), V_008F38_SQ_TEX_MIP_FILTER_LINEAR);
      nir_def *mip = nir_ubfe_imm(b, s2, 26, 2);
      nir_def *rounded = nir_ffloor(b, nir_fadd(b, lod,
                                   nir_bcsel(b, linear_mip, nir_imm_float(b, 0), nir_imm_float(b, 0.5f))));
      nir_def *level = nir_bcsel(b, nir_ieq_imm(b, mip, V_008F38_SQ_TEX_MIP_FILTER_NONE),
                               nir_imm_int(b, 0), nir_f2i32(b, rounded));
      nir_def *xy = linear_filter;
      nir_def *low = sample_level(b, &sample, point_sampler, level, xy, linear_z, mode);
      nir_def *mip_weight = nir_ffract(b, lod);
      nir_if *use_next = nir_push_if(b, nir_iand(b, linear_mip, nir_fgt_imm(b, mip_weight, 0)));
      nir_def *high = sample_level(b, &sample, point_sampler, nir_imin(b, nir_iadd_imm(b, level, 1), last),
                                   xy, linear_z, mode);
      nir_def *mixed = combine_taps(b, tex->dest_type, mode, low, high, mip_weight);
      nir_pop_if(b, use_next);
      nir_def *filtered = nir_if_phi(b, mixed, low);
      nir_push_else(b, use_taps);
      nir_def *clamped = emit_texture(b, &sample, nir_texop_txl, sampler_no_bias, sample.coord, lod,
                                      source(tex, nir_tex_src_offset));
      nir_pop_if(b, use_taps);
      software = nir_if_phi(b, filtered, clamped);
   } else {
      software = emit_texture(b, &sample, nir_texop_txl, sampler_no_bias, sample.coord, lod,
                              source(tex, nir_tex_src_offset));
   }
   nir_pop_if(b, use_software);
   nir_def *result = nir_if_phi(b, software, native);
   nir_def_replace(old_result, result);
   return true;
}

/* GFX11 has offset gathers only at the descriptor's base mip. Select the
 * requested mip in a temporary descriptor and issue the level-zero form. */
static bool
lower_gather_offset(nir_builder *b, nir_tex_instr *tex, void *unused)
{
   /* A non-uniform descriptor may still be an address rather than the
    * materialized image descriptor required by the mip rewrite.
    */
   if (tex->texture_non_uniform || tex->sampler_non_uniform ||
       tex->op != nir_texop_tg4 || !source(tex, nir_tex_src_offset))
      return false;

   int image_index = nir_tex_instr_src_index(tex, nir_tex_src_texture_handle);
   int lod_index = nir_tex_instr_src_index(tex, nir_tex_src_lod);
   int bias_index = nir_tex_instr_src_index(tex, nir_tex_src_bias);
   if (image_index < 0 || tex->src[image_index].src.ssa->num_components != 8 ||
       (lod_index < 0 && bias_index < 0 && !tex->is_gather_implicit_lod))
      return false;
   if (lod_index >= 0 && nir_src_is_const(tex->src[lod_index].src) &&
       nir_src_as_float(tex->src[lod_index].src) == 0.0f && bias_index < 0)
      return false;

   nir_def *image = tex->src[image_index].src.ssa;
   nir_def *coord = source(tex, nir_tex_src_coord);
   nir_def *sampler = source(tex, nir_tex_src_sampler_handle);
   if (lod_index < 0 && nir_shader_supports_implicit_lod(b->shader) && (!coord || !sampler))
      return false;

   b->cursor = nir_before_instr(&tex->instr);
   nir_def *lod;
   if (lod_index >= 0) {
      lod = nir_f2f32(b, tex->src[lod_index].src.ssa);
   } else if (nir_shader_supports_implicit_lod(b->shader)) {
      const struct xclipse_sample sample = {tex, image, sampler, nir_f2f32(b, coord), 2};
      lod = sample_lambda(b, &sample, nir_imm_float(b, 0));
   } else {
      lod = bias_index >= 0 ? nir_f2f32(b, tex->src[bias_index].src.ssa) : nir_imm_float(b, 0);
   }

   nir_def *word = nir_channel(b, image, 3);
   nir_def *base = nir_ubfe_imm(b, word, 12, 4);
   nir_def *last = nir_ubfe_imm(b, word, 16, 4);
   lod = nir_fmin(b, nir_fmax(b, lod, nir_imm_float(b, -1)), nir_imm_float(b, 16));
   nir_def *level = nir_iadd_imm(b, nir_f2i32(b, nir_fceil(b, nir_fadd_imm(b, lod, 0.5f))), -1);
   level = nir_imin(b, nir_imax(b, level, nir_imm_int(b, 0)), nir_isub(b, last, base));
   word = nir_bitfield_insert(b, word, nir_iadd(b, base, level), nir_imm_int(b, 12), nir_imm_int(b, 4));
   nir_src_rewrite(&tex->src[image_index].src, nir_vector_insert_imm(b, image, word, 3));
   if (lod_index >= 0)
      nir_tex_instr_remove_src(tex, lod_index);
   bias_index = nir_tex_instr_src_index(tex, nir_tex_src_bias);
   if (bias_index >= 0)
      nir_tex_instr_remove_src(tex, bias_index);
   tex->is_gather_implicit_lod = false;
   return true;
}

bool
radv_nir_xclipse_sampling(nir_shader *shader, bool min_lod, bool minmax, bool filter_3d)
{
   unsigned features = (min_lod ? XCLIPSE_VIEW_LOD : 0) |
                       (minmax ? XCLIPSE_REDUCTION : 0) |
                       (filter_3d ? XCLIPSE_FILTER_3D : 0);
   bool progress = features && nir_shader_tex_pass(shader, lower_sampling, nir_metadata_none, &features);
   progress |= nir_shader_tex_pass(shader, lower_gather_offset, nir_metadata_none, NULL);
   return progress;
}
