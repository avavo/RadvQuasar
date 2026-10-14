/* SPDX-License-Identifier: MIT. Compare real ASTC 8x8 textures and their mip chain. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

int main(int argc, char **argv)
{
   if (argc != 6 && argc != 7) return 2;
   const bool full_fetch=argc==7&&!strcmp(argv[6],"full-fetch-hash");
   const bool hash_only=full_fetch||(argc==7&&!strcmp(argv[6],"fetch-hash"));
   const bool filtered=argc==7&&!hash_only;
   const bool anisotropic=filtered&&!strcmp(argv[6],"aniso");
   const bool implicit=anisotropic||(filtered&&!strcmp(argv[6],"implicit"));
   const bool bilinear=filtered&&!strcmp(argv[6],"bilinear");
   setvbuf(stdout, NULL, _IONBF, 0); spv_dir = argv[2];
   FILE *f = fopen(argv[3], "rb"); if (!f) return 2;
   fseek(f, 0, SEEK_END); long size = ftell(f); rewind(f);
   if (size < 64 || size > 16 * 1024 * 1024) return 2;
   uint8_t *bytes = malloc(size); if (!bytes) return 2;
   if (fread(bytes, 1, size, f) != (size_t)size) return 2; fclose(f);
   uint32_t header[16]; memcpy(header, bytes, 64);
   if (memcmp(bytes, "\xabKTX 11\xbb\r\n\x1a\n", 12) || header[3] != 0x04030201 ||
       header[11] || header[12] || header[13] != 1 ||
       (header[7] != 0x93b7 && header[7] != 0x93d7)) return 2;
   unsigned w = header[9], h = header[10];
   if (!w || !h || header[11] || header[12] || header[13] != 1) return 2;
   unsigned mips = header[14]; if (!mips || mips > 12) return 2;
   VkFormat format = !strcmp(argv[5], "srgb") ? VK_FORMAT_ASTC_8x8_SRGB_BLOCK : VK_FORMAT_ASTC_8x8_UNORM_BLOCK;
   probe_api_version = VK_API_VERSION_1_3;
   probe_astc_ldr = true; init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   Img src = img_new(format, w, h, mips, 1, VK_SAMPLE_COUNT_1_BIT,
      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
   Buf upload = buf_data(0, bytes, size);
   size_t offset = 64 + header[15]; VkBufferImageCopy regions[12];
   for (unsigned mip = 0; mip < mips; ++mip) {
      if (offset + 4 > (size_t)size) return 2;
      uint32_t length; memcpy(&length, bytes + offset, 4); offset += 4;
      unsigned mw = mipdim(w, mip), mh = mipdim(h, mip);
      if (length != ((mw + 7) / 8) * ((mh + 7) / 8) * 16 || offset + length > (size_t)size) return 2;
      regions[mip] = (VkBufferImageCopy){.bufferOffset = offset,
         .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, 1}, .imageExtent = {mw, mh, 1}};
      offset = (offset + length + 3) & ~(size_t)3;
   }
   VkCommandBuffer cb = cb_begin();
   barrier(cb, &src, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
   vkCmdCopyBufferToImage(cb, upload.buf, src.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, mips, regions);
   barrier(cb, &src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL); finish(cb);
   VkSampler sampler = smp_new((SmpDesc){.filter = filtered?VK_FILTER_LINEAR:VK_FILTER_NEAREST,
      .mip = filtered&&!bilinear?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST,
      .aniso=anisotropic?16:1,
      .addr = filtered?VK_SAMPLER_ADDRESS_MODE_REPEAT:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE});
   for (unsigned mip = 0; mip < mips; ++mip) {
      unsigned mw = filtered?64:mipdim(w, mip), mh = filtered?64:mipdim(h, mip);
      vkDestroyImageView(dev, src.view, NULL);
      VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = src.img,
         .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format,
         .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, filtered||full_fetch?0:mip, filtered||full_fetch?mips:1, 0, 1}};
      VKC(vkCreateImageView(dev, &vi, NULL, &src.view));
      Img dst = img_new(VK_FORMAT_R8G8B8A8_UNORM, mw, mh, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
      VkRenderPass rp = rp_new(&(RpDesc){.ncolor = 1, .color = {dst.fmt}});
      VkFramebuffer fb = fb_new(rp, 1, &dst.view, mw, mh);
      PipeDesc pd = pipe_defaults(rp, "fstri.vert", filtered||full_fetch?"astc-filter.frag":"rgb8-sample.frag", 1);
      VkPipeline pipe = pipe_new(&pd); cb = cb_begin();
      rp_begin(cb, rp, fb, mw, mh, 1, &(VkClearValue){0}); rect(cb, 0, 0, mw, mh);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
      ds_bind(cb, ds_new(src.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
      float constants[16]={0};if(filtered){constants[2]=mip+0.375f;constants[3]=implicit?1:2;}
      if(full_fetch)constants[2]=mip;
      push(cb, constants); vkCmdDraw(cb, 3, 1, 0, 0); vkCmdEndRenderPass(cb); finish(cb);
      Buf rb = buf_new((size_t)mw * mh * 4, 0); cb = cb_begin();
      VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {mw, mh, 1}};
      vkCmdCopyImageToBuffer(cb, dst.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &region);
      mem_barrier(cb); finish(cb);
      char name[1024]; snprintf(name, sizeof(name), "%s-mip%u-%ux%u.rgba", argv[4], mip, mw, mh);
      uint64_t hash=14695981039346656037ull;
      for(size_t i=0;i<(size_t)mw*mh*4;++i)hash=(hash^rb.map[i])*1099511628211ull;
      if(!hash_only){
         f = fopen(name, "wb"); if (!f || fwrite(rb.map, 1, (size_t)mw * mh * 4, f) != (size_t)mw * mh * 4) return 2;
         fclose(f);
      }
      printf("astc_ktx mip=%u format=%u size=%ux%u saved=%u hash=%016llx\n", mip, format, mw, mh,!hash_only,(unsigned long long)hash);
      vkResetDescriptorPool(dev, dpool, 0); vkDestroyPipeline(dev, pipe, NULL);
      vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL); drop_image(&dst); drop_buffer(&rb);
   }
   vkDestroySampler(dev, sampler, NULL); drop_image(&src); drop_buffer(&upload); free(bytes);
   vkDestroyDevice(dev, NULL); printf("astc_ktx_probe=PASS uploaded=%u sampled=%u\n", mips, mips); return 0;
}
