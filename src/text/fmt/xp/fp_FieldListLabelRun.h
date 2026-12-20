/* AbiWord
 * Copyright (C) 1998,1999 AbiSource, Inc.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301 USA.
 */

#ifndef FP_FIELD_LIST_LABEL_RUN_H
#define FP_FIELD_LIST_LABEL_RUN_H

#include <string>

#include "ut_types.h"
#include "ut_bytebuf.h"
#include "fp_Run.h"

class GR_Image;

class ABI_EXPORT fp_FieldListLabelRun : public fp_FieldRun
{
public:
	fp_FieldListLabelRun(fl_BlockLayout* pBL, UT_uint32 iOffsetFirst, UT_uint32 iLen);
	virtual ~fp_FieldListLabelRun();

	virtual bool			calculateValue(void) override;
	virtual bool            isListLabelField(void) { return true;}

private:
	virtual void			_lookupProperties(const PP_AttrProp * pSpanAP,
											  const PP_AttrProp * pBlockAP,
											  const PP_AttrProp * pSectionAP,
											  GR_Graphics * pG) override;

	virtual void			_draw(dg_DrawArgs*) override;
	virtual bool			_recalcWidth(void) override;
	void					_ensureBulletImage(GR_Graphics * pG);

	std::string				m_sBulletImage;
	GR_Image *				m_pBulletImage;
	UT_sint32				m_iBulletWidth;
	UT_sint32				m_iBulletHeight;
};


#endif	//FP_FIELD_LIST_LABEL_RUN_H
