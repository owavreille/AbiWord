/* AbiCollab Serialization & Packet Bounds Unit Tests
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <climits>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

#define SERIALIZATION_TEST 1
#include "Serialization.h"
#include "PendingJoin.h"
#include "TcpLoopback.h"

namespace {

int g_failures = 0;

void expect(bool cond, const char * msg)
{
	if (cond)
		return;
	std::fprintf(stderr, "FAIL: %s\n", msg);
	++g_failures;
}

} // namespace

int main()
{
	// 1. POD + CompactInt + std::string + std::vector<int> round-trip
	{
		OStrArchive out;
		int a = 0;
		int b = 42;
		int c = 123456;
		int d = -9876;
		std::string s = "AbiCollab UTF-8 \xc3\xa9\xc3\xa0\xc3\xa7 \xe2\x82\xac";
		std::vector<int> vec = { 1, -2, 300, 40000 };
		bool flag = true;

		out << COMPACT_INT(a) << COMPACT_INT(b) << COMPACT_INT(c) << COMPACT_INT(d);
		out << s << vec << flag;
		expect(!out.failed(), "saving archive should succeed");
		expect(out.Size() > 0, "serialized output must be non-empty");

		IStrArchive in(out.getData());
		int ra = -1, rb = -1, rc = -1, rd = 0;
		std::string rs;
		std::vector<int> rvec;
		bool rflag = false;

		in << COMPACT_INT(ra) << COMPACT_INT(rb) << COMPACT_INT(rc) << COMPACT_INT(rd);
		in << rs << rvec << rflag;
		expect(!in.failed(), "loading valid archive should succeed");
		expect(in.EndOfFile(), "archive should reach EOF after reading all fields");
		expect(ra == a && rb == b && rc == c && rd == d, "CompactInt values round-trip");
		expect(rs == s, "UTF-8 string round-trips");
		expect(rvec == vec, "POD vector round-trips");
		expect(rflag == flag, "bool round-trips");
	}

	// 2. Truncated buffer must fail cleanly instead of reading out of bounds
	{
		OStrArchive out;
		std::string s = "Hello Collaboration";
		out << s;
		const std::string truncated = out.getData().substr(0, 4);

		IStrArchive in(truncated);
		std::string rs = "untouched";
		in << rs;
		expect(in.failed(), "truncated string must fail deserialization");
		expect(rs.empty(), "failed string read must clear output");
	}

	// 3. Oversized vector count (> 1<<20) must be rejected without OOM
	{
		OStrArchive out;
		unsigned int hugeCount = (1u << 22);
		out << COMPACT_INT(hugeCount);

		IStrArchive in(out.getData());
		std::vector<int> rvec;
		in << rvec;
		expect(in.failed(), "oversized vector count must be rejected");
		expect(rvec.empty(), "rejected vector must remain empty");
	}

	// 4. Skip past EOF must fail safely
	{
		IStrArchive in(std::string("abc"));
		in.Skip(10);
		expect(in.failed(), "Skip past EOF must fail");
		expect(in.EndOfFile(), "failed archive reports EOF");
	}

	// 5. Unsolicited join responses must be rejected until a join was requested
	{
		PendingJoinSet pending;
		expect(!pending.consume("sess-1", "buddy-a"), "a join response without a pending request is rejected");
		pending.note("sess-1", "buddy-a");
		expect(!pending.consume("sess-1", "buddy-b"), "a join response from another buddy is rejected");
		expect(pending.consume("sess-1", "buddy-a"), "the matching pending join is accepted once");
		expect(!pending.consume("sess-1", "buddy-a"), "a consumed join cannot be replayed");
	}

	// 6. Cleartext collaboration stays on loopback
	{
		expect(abi_collab_host_is_loopback("localhost"), "localhost is loopback");
		expect(abi_collab_host_is_loopback("127.0.0.1"), "127.0.0.1 is loopback");
		expect(abi_collab_host_is_loopback("127.0.0.2"), "127.0.0.0/8 is loopback");
		expect(abi_collab_host_is_loopback("::1"), "::1 is loopback");
		expect(!abi_collab_host_is_loopback("192.168.1.10"), "a LAN address is refused");
		expect(!abi_collab_host_is_loopback("example.com"), "a remote hostname is refused");
	}

	// 7. CompactInt extreme signed bounds (INT_MIN / INT_MAX) without UB
	{
		OStrArchive out;
		int vMin = INT_MIN;
		int vMax = INT_MAX;
		int vNeg1 = -1;
		out << COMPACT_INT(vMin) << COMPACT_INT(vMax) << COMPACT_INT(vNeg1);
		expect(!out.failed(), "saving extreme CompactInt values succeeds");

		IStrArchive in(out.getData());
		int rMin = 0, rMax = 0, rNeg1 = 0;
		in << COMPACT_INT(rMin) << COMPACT_INT(rMax) << COMPACT_INT(rNeg1);
		expect(!in.failed() && in.EndOfFile(), "loading extreme CompactInt values succeeds");
		expect(rMin == INT_MIN && rMax == INT_MAX && rNeg1 == -1, "INT_MIN/INT_MAX/-1 round-trip");
	}

	if (g_failures != 0)
	{
		std::fprintf(stderr, "%d collab test failure(s)\n", g_failures);
		return 1;
	}
	return 0;
}
