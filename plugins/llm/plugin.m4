
LLM_CFLAGS=
LLM_LIBS=
LLM_CURL_CFLAGS=
LLM_CURL_LIBS=

llm_deps="no"

if test "$enable_llm" != ""; then

PKG_CHECK_EXISTS([libcurl],
[
	llm_deps="yes"
], [
	if test "$enable_llm" = "yes"; then
		AC_MSG_ERROR([llm plugin: libcurl is required])
	else
		AC_MSG_WARN([llm plugin: libcurl not found, skipping plugin])
	fi
])

fi

if test "$enable_llm" = "yes" || \
   test "$llm_deps" = "yes"; then

PKG_CHECK_MODULES(LLM_CURL,[libcurl])

llm_pkgs="libcurl"
llm_has_libsecret="no"
if test "$TOOLKIT" = "gtk"; then
	llm_pkgs="$llm_pkgs gtk+-3.0"
	PKG_CHECK_EXISTS([libsecret-1],
	[
		llm_pkgs="$llm_pkgs libsecret-1"
		llm_has_libsecret="yes"
	], [
		AC_MSG_WARN([llm plugin: libsecret-1 not found, API key stored without system keyring])
	])
fi
PKG_CHECK_MODULES(LLM,[$llm_pkgs])

test "$enable_llm" = "auto" && PLUGINS="$PLUGINS llm"

LLM_CFLAGS="$LLM_CFLAGS "'${PLUGIN_CFLAGS}'
LLM_LIBS="$LLM_LIBS "'${PLUGIN_LIBS}'

if test "$llm_has_libsecret" = "yes"; then
	LLM_CFLAGS="$LLM_CFLAGS -DHAVE_LIBSECRET=1"
fi

fi

AC_SUBST([LLM_CFLAGS])
AC_SUBST([LLM_LIBS])
AC_SUBST([LLM_CURL_CFLAGS])
AC_SUBST([LLM_CURL_LIBS])
