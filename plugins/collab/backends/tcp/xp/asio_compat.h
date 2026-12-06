/* AbiCollab - Code to enable the modification of remote documents.
 * Copyright (C) 2007-2026 AbiWord contributors
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef ABI_ASIO_COMPAT_H
#define ABI_ASIO_COMPAT_H

#include <boost/version.hpp>

/* Boost 1.87 removed io_service. The TCP backend still speaks that API. */
#if BOOST_VERSION >= 108700
#include <boost/asio/executor_work_guard.hpp>
#include <boost/asio/io_context.hpp>

namespace boost {
namespace asio {

class io_service : public io_context
{
public:
	io_service() : io_context() {}
	explicit io_service(int concurrency_hint) : io_context(concurrency_hint) {}
	void reset() { restart(); }

	class work
	{
	public:
		explicit work(io_service & context)
			: m_guard(make_work_guard(static_cast<io_context &>(context)))
		{
		}
	private:
		executor_work_guard<io_context::executor_type> m_guard;
	};
};

}
}
#endif

#endif
