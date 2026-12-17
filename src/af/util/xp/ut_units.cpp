/* AbiSource Program Utilities
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2023 Hubert Figuière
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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

#include "ut_types.h"
#include "ut_misc.h"
#include "ut_assert.h"

/* The file format and the internal strings use a period. A dialog on a
   French system hands us a comma. When the text has a comma and no period,
   treat the comma as the decimal mark. A value that already contains a
   period is left alone. */
static const char * s_usePeriodDecimal(const char * sz, char * buf, size_t buflen)
{
	if (!sz || !buf || buflen < 2)
		return sz;

	bool hasComma = false;
	for (const char * p = sz; *p; ++p)
	{
		if (*p == '.')
			return sz;
		if (*p == ',')
			hasComma = true;
	}
	if (!hasComma)
		return sz;

	size_t i = 0;
	for (; sz[i] && i + 1 < buflen; ++i)
		buf[i] = (sz[i] == ',') ? '.' : sz[i];
	buf[i] = 0;
	return buf;
}
#include "ut_string.h"
#include "ut_units.h"
#include "ut_debugmsg.h"

const char * UT_dimensionName(UT_Dimension dim)
{
	switch (dim)
	{
	case DIM_IN:
		return "in";

	case DIM_CM:
		return "cm";

	case DIM_MM:
	   	return "mm";

	case DIM_PI:
		return "pi";

	case DIM_PT:
		return "pt";

	case DIM_PX:
	   	return "px";

	case DIM_PERCENT:
		return "%";

	case DIM_none:
		return "";

	default:
		UT_ASSERT(UT_NOT_IMPLEMENTED);
		return "in";
	}
}

static UT_Dimension s_parseUnit(const char * p, UT_Dimension fallback)
{
	if (p && *p)
	{
		while (*p && isspace(static_cast<unsigned char>(*p)))
			p++;

		switch (p[0])
		{
		case 'i':
		case 'I':
			if (g_ascii_strcasecmp(p, "in") == 0 || g_ascii_strcasecmp(p, "inch") == 0)
				return DIM_IN;
			break;
		case 'c':
		case 'C':
			if (g_ascii_strcasecmp(p, "cm") == 0)
				return DIM_CM;
			break;
		case 'm':
		case 'M':
			if (g_ascii_strcasecmp(p, "mm") == 0)
				return DIM_MM;
			break;
		case 'p':
		case 'P':
			if (g_ascii_strcasecmp(p, "pt") == 0)
				return DIM_PT;
			if (g_ascii_strcasecmp(p, "px") == 0)
				return DIM_PX;
			if (g_ascii_strcasecmp(p, "pi") == 0 || g_ascii_strcasecmp(p, "pc") == 0)
				return DIM_PI;
			break;
		case '%':
			if (p[1] == '\0')
				return DIM_PERCENT;
			break;
		case '\0':
			return fallback;
		default:
			break;
		}

		UT_DEBUGMSG(("ut_units - unknown unit presented '%s' \n", p));
		UT_ASSERT_NOT_REACHED();
	}

	return fallback;
}

static double s_parseDimension(const char * sz, UT_Dimension & outDim, UT_Dimension fallback)
{
	if (!sz || !*sz)
	{
		outDim = fallback;
		return 0.0;
	}

	char * p = nullptr;
	char normalized[128];
	const char * parse = s_usePeriodDecimal(sz, normalized, sizeof(normalized));
	double val = g_ascii_strtod(parse, &p);
	outDim = s_parseUnit(p, fallback);
	return val;
}

UT_Dimension UT_determineDimension(const char * sz, UT_Dimension fallback)
{
	UT_Dimension dim = fallback;
	s_parseDimension(sz, dim, fallback);
	return dim;
}

double UT_convertInchesToDimension(double inches, UT_Dimension dim)
{
	double valueScaled = inches;

	switch (dim)
	{
	case DIM_none:
	case DIM_PERCENT:
	case DIM_IN:
		valueScaled = inches;
		break;
	case DIM_CM:	valueScaled = (inches * 2.54);	break;
	case DIM_MM:    valueScaled = (inches * 25.4);  break;
	case DIM_PI:	valueScaled = (inches * 6.0);		break;
	case DIM_PT:	valueScaled = (inches * 72.0);	break;
	case DIM_PX:    valueScaled = (inches * 72.0); break;
	default:
		UT_ASSERT(UT_NOT_IMPLEMENTED);
		break;
	}

	return valueScaled;
}

double UT_convertDimensions(double f, UT_Dimension from, UT_Dimension to)
{
	double valueScaled = UT_convertDimToInches(f, from);
	return UT_convertInchesToDimension(valueScaled, to);
}

const char * UT_convertInchesToDimensionString(UT_Dimension dim, double valueInInches, const char * szPrecision)
{
	// return pointer to static buffer -- use it quickly.
	return UT_formatDimensionString(dim, UT_convertInchesToDimension(valueInInches, dim), szPrecision);
}

/*!
* FIXME ROB this should be in sync with UT_getDimensionPrecision
*/
const char * UT_formatDimensionString(UT_Dimension dim, double value, const char * szPrecision)
{
	// return pointer to static buffer -- use it quickly.
	// Uses g_ascii_formatd so the decimal mark is always '.' without mutating LC_NUMERIC.

	static char buf[100];
	const char * defPrec = "";
	const char * suffix = "";

	switch (dim)
	{
	case DIM_IN:
		// (1/16th (0.0625) is smallest unit the ui will
		// let them enter (via the TopRuler), so let's
		// set the precision so that we get nice roundoff.
		defPrec = ".4";
		suffix = "in";
		break;

	case DIM_CM:
		defPrec = ".2";
		suffix = "cm";
		break;

	case DIM_MM:
		defPrec = ".1";
		suffix = "mm";
		break;

	case DIM_PI:
		defPrec = ".0";
		suffix = "pi";
		break;

	case DIM_PT:
		defPrec = ".0";
		suffix = "pt";
		break;

	case DIM_PX:
		defPrec = ".0";
		suffix = "px";
		break;

	case DIM_none:
		defPrec = "";
		suffix = "";
		break;

	case DIM_PERCENT:
		defPrec = "";
		suffix = "%";
		break;

	default:
		UT_ASSERT(UT_NOT_IMPLEMENTED);
		break;
	}

	const char * prec = (szPrecision && *szPrecision) ? szPrecision : defPrec;
	char numFmt[64];
	snprintf(numFmt, sizeof(numFmt), "%%%.32sf", prec);
	char numBuf[80];
	g_ascii_formatd(numBuf, sizeof(numBuf), numFmt, value);
	snprintf(buf, sizeof(buf), "%s%s", numBuf, suffix);

	return buf;
}

const char * UT_reformatDimensionString(UT_Dimension dim, const char *sz, const char * szPrecision)
{
	UT_ASSERT(sz);  // this function segfaults if it gets a null
	if (!sz)	// if we really need to give it a null, we make it = 0in
	{
		sz = "0.0in";
		UT_DEBUGMSG(("UT_reformatDimensionString just made the assumption null = 0.0in\n"));
	}
	UT_Dimension dimOld = dim;
	double d = s_parseDimension(sz, dimOld, dim);

	if (dimOld != dim)
	{
		double dInches = (d == 0.0) ? 0.0 : UT_convertDimToInches(d, dimOld);
		d = UT_convertInchesToDimension(dInches, dim);
	}

	return UT_formatDimensionString(dim, d, szPrecision);
}

/*!
 * This method increments a dimensionned string by the amount given.
\param const char * dimString - string to be incremented.
\param amount of increment.
*/
const char * UT_incrementDimString(const char * dimString, double inc)
{
	UT_Dimension dim = DIM_IN;
	double val = s_parseDimension(dimString, dim, DIM_IN);
	val += inc;
	return UT_formatDimensionString(dim, val);
}


/*!
 * This method multiplys a dimensionned string by the amount given.
\param const char * dimString - string to be incremented.
\param amount to be multiplied.
*/
const char * UT_multiplyDimString(const char * dimString, double mult)
{
	UT_Dimension dim = DIM_IN;
	double val = s_parseDimension(dimString, dim, DIM_IN);
	val *= mult;
	return UT_formatDimensionString(dim, val);
}


double UT_convertToInches(const char* s)
{
	if (!s || !*s)
		return 0.;

	char * p = nullptr;
	char normalized[128];
	const char * parse = s_usePeriodDecimal(s, normalized, sizeof(normalized));
	double f = g_ascii_strtod(parse, &p);

	if (f == 0.)
		return 0.;

	UT_Dimension dim = s_parseUnit(p, static_cast<UT_Dimension>(-1));
	return UT_convertDimToInches(f, dim);
}

double UT_convertDimToInches (double f, UT_Dimension dim)
{
  double result = 0.0;
  switch(dim)
    {
    case DIM_IN: result = f;        break;
    case DIM_PI: result = f / 6;    break;
    case DIM_PT: result = f / 72;   break;
    case DIM_CM: result = f / 2.54; break;
    case DIM_MM: result = f / 25.4; break;
    case DIM_PX: result = f / 72; break;
    default:
      UT_DEBUGMSG(("Unknown dimension type: %d", dim));
      UT_ASSERT_NOT_REACHED();
      result = f;
    }
  return result;
}

double UT_convertToPoints(const char* s)
{
	if (!s || !*s)
		return 0.;

	double result = 0.;
	UT_Dimension dim = static_cast<UT_Dimension>(-1);
	double f = s_parseDimension(s, dim, static_cast<UT_Dimension>(-1));

	switch(dim)
	  {
	  case DIM_PT: result = f;             break;
	  case DIM_PI: result = f * 12;        break; // ie, 72 / 6
	  case DIM_IN: result = f * 72;        break;
	  case DIM_CM: result = f * 72 / 2.54; break;
	  case DIM_MM: result = f * 72 / 25.4; break;
	  case DIM_PX: result = f ; break;
	  default:
	    UT_DEBUGMSG(("Unknown dimension type for: %s", s));
	    UT_ASSERT_NOT_REACHED();
	    if(f > 0.9)
	    {
		result = f;
	    }
	    else
	    {
		result = 12.; // default for a font-size
	    }
	  }

	return result;
}

UT_sint32 UT_convertToLogicalUnits(const char* s)
{
	return static_cast<UT_sint32>(UT_convertToInches(s) * UT_LAYOUT_RESOLUTION);
}

UT_sint32 UT_convertSizeToLayoutUnits(double Value, UT_Dimension dim)
{
	return static_cast<UT_sint32>(UT_convertDimToInches(Value, dim) * UT_LAYOUT_RESOLUTION);
}

double UT_convertDimensionless(const char * sz)
{
	UT_return_val_if_fail(sz, 0);

	// Locale-independent parsing via g_ascii_strtod (avoids setlocale churn).
	char normalized[128];
	const char * parse = s_usePeriodDecimal(sz, normalized, sizeof(normalized));
	return g_ascii_strtod(parse, nullptr);
}

const char * UT_convertToDimensionlessString(double value, const char * szPrecision)
{
	// return pointer to static buffer -- use it quickly.
	static char buf[100];

	char bufFormat[64];
	snprintf(bufFormat, sizeof(bufFormat), "%%%.32sf",
	         ((szPrecision && *szPrecision) ? szPrecision : ""));
	g_ascii_formatd(buf, sizeof(buf), bufFormat, value);

	return buf;
}

bool UT_hasDimensionComponent(const char * sz)
{
	// TODO : check against known units instead of taking any
	// TODO : ASCII chars after a number as a sign of units.

	if (!sz)
		return false;

	char *p = nullptr;
	char normalized[128];
	const char * parse = s_usePeriodDecimal(sz, normalized, sizeof(normalized));
	g_ascii_strtod(parse, &p);

	// if we landed on non-nullptr, unit component
	return (p && *p);
}

UT_sint32 UT_paperUnits(const char * sz)
{
	// convert string in form "8.5in" into "paper" units.
	// paper units are a relatively low-resolution (say
	// 1/100 inch) but are suitable for specifying margins,
	// etc. -- stuff relative to the actual paper.

	if (!sz || !*sz)
		return 0;

	double dInches = UT_convertToInches(sz);
	double dResolution = UT_PAPER_UNITS_PER_INCH;

	return static_cast<UT_sint32>(dInches * dResolution);
}

/*!
  Converts paper units into inches.
  \param1 quantity of paper units
  \return corresponding quantity of inches

  This function uses the UT_PAPER_UNITS_PER_INCH constant
  to convert paper units into inches.

  Paper units are a relatively low-resolution measurement (say
  1/100 inch) but are suitable for specifying margins,
  etc. -- stuff relative to the actual paper.

  \see    UT_paperUnits
  \see    UT_paperUnitsFromInches
*/

double    UT_inchesFromPaperUnits(UT_sint32 iPaperUnits)
{
	double dResolution = UT_PAPER_UNITS_PER_INCH;

	return (static_cast<double>(iPaperUnits) / dResolution);
}

/*!
  Converts inches into paper units.
  \param1 quantity of inches
  \return corresponding quantity of paper units

  This function uses the UT_PAPER_UNITS_PER_INCH constant
  to convert paper units into inches.  Unlike UT_paperUnits,
  this function does not require a string as input.

  Paper units are a relatively low-resolution measurement (say
  1/100 inch) but are suitable for specifying margins,
  etc. -- stuff relative to the actual paper.

  \see    UT_paperUnits
  \see    UT_paperUnitsFromInches
*/
UT_sint32 UT_paperUnitsFromInches(double dInches)
{
	double dResolution = UT_PAPER_UNITS_PER_INCH;

	return static_cast<UT_sint32>(dInches * dResolution);
}

UT_sint32 UT_layoutUnitsFromPaperUnits(UT_sint32 iPaperUnits)
{
	// convert number in paper units (see above) into
	// "layout" units.

	return (UT_LAYOUT_RESOLUTION * iPaperUnits / UT_PAPER_UNITS_PER_INCH);
}

const char * UT_formatDimensionedValue(double value,
									   const char * szUnits,
									   const char * szPrecision)
{
	// format the given value into a static buffer with
	// the optional format precision and using the given
	// physical units.

	static char buf[100];

	const char * szValue = UT_convertToDimensionlessString(value,szPrecision);

	snprintf(buf, sizeof(buf), "%s%s", szValue, szUnits ? szUnits : "");

	return buf;
}

double UT_convertToDimension(const char* s, UT_Dimension dim)
{
	if (!s || !*s)
		return 0.0;

	UT_Dimension dimOld = dim;
	double d = s_parseDimension(s, dimOld, dim);

	// if needed, switch unit systems and round off
	if (dimOld != dim)
	{
		double dInches = (d == 0.0) ? 0.0 : UT_convertDimToInches(d, dimOld);
		d = UT_convertInchesToDimension(dInches, dim);
	}

	return d;
}

bool UT_isValidDimensionString(const char * sz, size_t max_length)
{
	// Check for validity of the input: the first part (before the dimension specifier)
	// should only contain an optional leading '-', the characters '0'..'9', and/or at most one '.' or ','.
	// At least one digit is required. The last part possibly containing the dim specifier is not checked.
	// This is not perfect, but good enough for most purposes. Feel g_free to improve the test.
	if (!sz || !*sz)
		return false;

	if (max_length > 0 && (strlen(sz) > max_length))
		return false;

	const gchar* p = sz;
	if (*p == '-')
		p++;

	bool valid = true;
	bool seenDecSep = false;
	int digitCount = 0;
	while (*p && valid)
	{
		const unsigned char uc = static_cast<unsigned char>(*p);
		const bool decimal = (*p == '.') || (*p == ',');
		if (isdigit(uc))
		{
			digitCount++;
		}
		else if (decimal && !seenDecSep)
		{
			seenDecSep = true;
		}
		else
		{
			valid = false;
		}
		p++;
	}
	return digitCount > 0;
}

/*!
* Returns the user visible precision (number of decimal digits)
* for a certain dimensions.
*/
UT_uint32 UT_getDimensionPrecision (UT_Dimension dim)
{
	switch (dim)
	{
		case DIM_IN:
			return 2;
		case DIM_CM:
			return 1;
		case DIM_MM:
		case DIM_PI:
		case DIM_PT:
		case DIM_PX:
			return 0;
		default:
			UT_ASSERT(UT_NOT_IMPLEMENTED);
			return 1;
	}
}

/*!
* Returns the user visible resolution
* for a certain dimension.
*/
double UT_getDimensionResolution (UT_Dimension dim)
{
	switch (dim)
	{
		case DIM_IN:
			return 0.1;
		case DIM_CM:	
			return 0.5;
		case DIM_PI:
			return 1;
		case DIM_MM:
			return 5;
		case DIM_PT:	
			return 10;
		case DIM_PX:
			return 10;
		case DIM_PERCENT:
			return 1;
		default:
			UT_ASSERT(UT_NOT_IMPLEMENTED);
			return 1;
	}	
}

/*!
 * Convert a percentage to a double precision fractional value
 */
double  UT_convertFraction(const char * pszFrac)
{
	UT_Dimension dim = DIM_IN;
	double res = s_parseDimension(pszFrac, dim, DIM_IN);
	if (dim == DIM_PERCENT)
	{
		res /= 100.;
	}
	return res;
}
