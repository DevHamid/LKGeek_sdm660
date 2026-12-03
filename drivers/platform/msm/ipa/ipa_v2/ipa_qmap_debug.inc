/* Debug-only, explicitly requested IPA_IOC_DUMP; no table/register writes. */
static void ipa_wan_dump_mem(const char *name, unsigned int ip,
		unsigned int idx, const struct ipa_mem_buffer *mem)
{
	unsigned int j, n;
	const u32 *p = mem->base;

	if (!p || !mem->size)
		return;
	n = min_t(unsigned int, mem->size / sizeof(u32), 32);
	for (j = 0; j + 3 < n; j += 4)
		pr_info("ipa-live: %s ip=%u idx=%u word=%u %08x %08x %08x %08x\n",
			name, ip, idx, j, p[j], p[j + 1], p[j + 2], p[j + 3]);
}

static void ipa_wan_dump_sram(void __iomem *sram, const char *kind,
		unsigned int ip, unsigned int idx, u32 offset)
{
	u32 h, off;
	unsigned int j;

	if (!sram || offset + 4 > ipa_ctx->smem_sz)
		return;
	h = ioread32(sram + offset);
	pr_info("ipa-live: HW_%s ip=%u idx=%u slot=%#x header=%#x\n",
		kind, ip, idx, offset, h);
	/* IPA-v2 uses bit zero for a local SRAM table. Never dereference an
	 * arbitrary modem DMA/IOVA pointer in the AP address space. */
	if (!(h & 1))
		return;
	off = h & ~3U;
	if (off + 64 > ipa_ctx->smem_sz)
		return;
	for (j = 0; j < 16; j += 4)
		pr_info("ipa-live: HW_%s_BODY ip=%u idx=%u word=%u %08x %08x %08x %08x\n",
			kind, ip, idx, j, ioread32(sram + off + j * 4),
			ioread32(sram + off + (j + 1) * 4),
			ioread32(sram + off + (j + 2) * 4),
			ioread32(sram + off + (j + 3) * 4));
}

static void ipa_wan_dump_state(void)
{
	struct ipa_rt_tbl *rt;
	struct ipa_rt_entry *r;
	struct ipa_flt_entry *f;
	struct ipa_flt_tbl *ft;
	struct ipa_ep_context *ep;
	unsigned int ip, i, j, roff, foff;
	void __iomem *sram;
	phys_addr_t phys;

	if (ipa_ctx->ipa_hw_type < IPA_HW_v2_0)
		return;
	phys = ipa_ctx->ipa_wrapper_base + ipa_ctx->ctrl->ipa_reg_base_ofst +
		IPA_SRAM_DIRECT_ACCESS_N_OFST_v2_0(0);
	sram = ioremap(phys, ipa_ctx->smem_sz);
	mutex_lock(&ipa_ctx->lock);
	pr_info("ipa-live: BEGIN hw=%u pipes=%u modem_flt=%u smem=%u restricted=%u route=%#x filter=%#x\n",
		ipa_ctx->ipa_hw_type, ipa_ctx->ipa_num_pipes,
		ipa_ctx->modem_cfg_emb_pipe_flt, ipa_ctx->smem_sz,
		ipa_ctx->smem_restricted_bytes,
		ipa_read_reg(ipa_ctx->mmio, IPA_ROUTE_OFST_v1_1),
		ipa_read_reg(ipa_ctx->mmio, IPA_FILTER_OFST_v1_1));
	for (i = 0; i < ipa_ctx->ipa_num_pipes; i++) {
		ep = &ipa_ctx->ep[i];
		pr_info("ipa-live: EP=%u valid=%u client=%u sys=%u sps=%u cb=%ps skip=%u rt=%u dst=%u hdr=%#x mode=%#x route=%#x ctrl=%#x cfg=%#x hdr_ext=%#x meta_mask=%#x\n",
			i, ep->valid, ep->client, !!ep->sys, !!ep->ep_hdl,
			ep->client_notify, ep->skip_ep_cfg, ep->rt_tbl_idx,
			ep->dst_pipe_index,
			ipa_read_reg(ipa_ctx->mmio, IPA_ENDP_INIT_HDR_N_OFST_v2_0(i)),
			ipa_read_reg(ipa_ctx->mmio, IPA_ENDP_INIT_MODE_N_OFST_v2_0(i)),
			ipa_read_reg(ipa_ctx->mmio, IPA_ENDP_INIT_ROUTE_N_OFST_v2_0(i)),
			ipa_read_reg(ipa_ctx->mmio, IPA_ENDP_INIT_CTRL_N_OFST(i)),
			ipa_read_reg(ipa_ctx->mmio, IPA_ENDP_INIT_CFG_n_OFST(i)),
			ipa_read_reg(ipa_ctx->mmio, IPA_ENDP_INIT_HDR_EXT_n_OFST_v2_0(i)),
			ipa_read_reg(ipa_ctx->mmio, IPA_ENDP_INIT_HDR_METADATA_MASK_n_OFST(i)));
	}
	for (ip = 0; ip < IPA_IP_MAX; ip++) {
		list_for_each_entry(rt, &ipa_ctx->rt_tbl_set[ip].head_rt_tbl_list, link) {
			j = 0;
			list_for_each_entry(r, &rt->head_rt_rule_list, link) {
				pr_info("ipa-live: RT ip=%u idx=%u name=%s rule=%u handle=%u dst=%u pipe=%d hdr=%u mask=%#x retain=%u\n",
					ip, rt->idx, rt->name, j++, r->id,
					r->rule.dst, ipa2_get_ep_mapping(r->rule.dst),
					r->rule.hdr_hdl, r->rule.attrib.attrib_mask,
					r->rule.retain_hdr);
			}
			ipa_wan_dump_mem("RT_BODY", ip, rt->idx, &rt->curr_mem);
		}
		for (i = 0; i <= ipa_ctx->ipa_num_pipes; i++) {
			ft = i == ipa_ctx->ipa_num_pipes ? &ipa_ctx->glob_flt_tbl[ip] :
				&ipa_ctx->flt_tbl[i][ip];
			j = 0;
			list_for_each_entry(f, &ft->head_flt_rule_list, link) {
				pr_info("ipa-live: FLT ip=%u ep=%u rule=%u handle=%u action=%u rt=%u retain=%u eq=%u bitmap=%#x mask=%#x meta=%#x/%#x\n",
					ip, i, j++, f->id, f->rule.action,
					f->rt_tbl ? f->rt_tbl->idx : f->rule.rt_tbl_idx,
					f->rule.retain_hdr, f->rule.eq_attrib_type,
					f->rule.eq_attrib.rule_eq_bitmap,
					f->rule.attrib.attrib_mask,
					f->rule.attrib.meta_data,
					f->rule.attrib.meta_data_mask);
			}
			ipa_wan_dump_mem("FLT_BODY", ip, i, &ft->curr_mem);
		}
		roff = ipa_ctx->smem_restricted_bytes +
			(ip ? IPA_MEM_PART(v6_rt_ofst) : IPA_MEM_PART(v4_rt_ofst));
		foff = ipa_ctx->smem_restricted_bytes +
			(ip ? IPA_MEM_PART(v6_flt_ofst) : IPA_MEM_PART(v4_flt_ofst));
		for (i = 0; i < 16; i++)
			ipa_wan_dump_sram(sram, "RT", ip, i, roff + i * 4);
		for (i = 0; i <= ipa_ctx->ipa_num_pipes; i++)
			ipa_wan_dump_sram(sram, "FLT", ip, i, foff + 4 + i * 4);
	}
	pr_info("ipa-live: END\n");
	mutex_unlock(&ipa_ctx->lock);
	if (sram)
		iounmap(sram);
}
