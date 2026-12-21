/* AbiCollab
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#pragma once

#include <set>
#include <string>

class PendingJoinSet
{
public:
	void note(const std::string & sessionId, const std::string & buddy)
	{
		if (sessionId.empty() || buddy.empty())
			return;
		m_keys.insert(sessionId + "\n" + buddy);
	}

	bool consume(const std::string & sessionId, const std::string & buddy)
	{
		if (sessionId.empty() || buddy.empty())
			return false;
		const std::string key = sessionId + "\n" + buddy;
		std::set<std::string>::iterator it = m_keys.find(key);
		if (it == m_keys.end())
			return false;
		m_keys.erase(it);
		return true;
	}

private:
	std::set<std::string> m_keys;
};
