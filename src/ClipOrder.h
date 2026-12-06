#pragma once

// Shared SQLite implementation for ordering and its one-time schema migration.
#include "sqlite/sqlite3mc_amalgamation.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

namespace ClipOrder
{
constexpr double InvalidSticky = -2147483647.0;

inline void Check(sqlite3* database, int result)
{
	if (result != SQLITE_OK)
		throw std::runtime_error(sqlite3_errmsg(database));
}

inline void Execute(sqlite3* database, const char* sql)
{
	Check(database, sqlite3_exec(database, sql, nullptr, nullptr, nullptr));
}

class ConnectionLock
{
public:
	explicit ConnectionLock(sqlite3* database)
		: mutex(database ? sqlite3_db_mutex(database) : nullptr)
	{
		if (!mutex)
			throw std::runtime_error("Ordering requires an open serialized SQLite connection");
		sqlite3_mutex_enter(mutex);
	}

	~ConnectionLock() { sqlite3_mutex_leave(mutex); }
	ConnectionLock(const ConnectionLock&) = delete;
	ConnectionLock& operator=(const ConnectionLock&) = delete;

private:
	sqlite3_mutex* mutex;
};

class Transaction
{
public:
	explicit Transaction(sqlite3* connection)
		: connectionLock(connection), database(connection)
	{
		// A shared connection may already hold a transaction owned by another caller.
		if (!sqlite3_get_autocommit(connection))
			throw std::runtime_error("Ordering rejected while another SQLite transaction is active");
		Execute(connection, "BEGIN IMMEDIATE");
		active = true;
	}

	~Transaction()
	{
		if (active && !sqlite3_get_autocommit(database))
			sqlite3_exec(database, "ROLLBACK", nullptr, nullptr, nullptr);
	}

	void Commit()
	{
		Execute(database, "COMMIT");
		active = false;
	}

	Transaction(const Transaction&) = delete;
	Transaction& operator=(const Transaction&) = delete;

private:
	ConnectionLock connectionLock;
	sqlite3* database;
	bool active = false;
};

class Statement
{
public:
	Statement(sqlite3* connection, const std::string& sql) : database(connection)
	{
		int result = sqlite3_prepare_v2(connection, sql.c_str(), -1, &statement, nullptr);
		if (result != SQLITE_OK)
		{
			sqlite3_finalize(statement);
			Check(connection, result);
		}
	}

	~Statement() { sqlite3_finalize(statement); }
	Statement(const Statement&) = delete;
	Statement& operator=(const Statement&) = delete;

	void Bind(int parameter, int value)
	{
		Check(database, sqlite3_bind_int(statement, parameter, value));
	}

	void Bind(int parameter, double value)
	{
		Check(database, sqlite3_bind_double(statement, parameter, value));
	}

	bool Next()
	{
		int result = sqlite3_step(statement);
		if (result == SQLITE_ROW)
			return true;
		if (result != SQLITE_DONE)
			Check(database, result);
		return false;
	}

	void Reset() { Check(database, sqlite3_reset(statement)); }
	int Int(int column) const { return sqlite3_column_int(statement, column); }
	double Double(int column) const { return sqlite3_column_double(statement, column); }
	bool IsNull(int column) const { return sqlite3_column_type(statement, column) == SQLITE_NULL; }

private:
	sqlite3* database;
	sqlite3_stmt* statement = nullptr;
};

struct MoveResult
{
	bool moved = false;
	bool sticky = false;
	double order = 0;
};

inline MoveResult MoveInTransaction(sqlite3* database, int targetId, int parentId,
	const std::string& filter, const std::string& sort, bool moveUp,
	const std::unordered_set<int>& selectedIds)
{
	const bool inGroup = parentId >= 0;
	const std::string orderColumn = inGroup ? "clipGroupOrder" : "clipOrder";
	const std::string stickyColumn = inGroup ? "stickyClipGroupOrder" : "stickyClipOrder";
	int isGroup = 0;
	bool sticky = false;
	{
		Statement target(database, "SELECT bIsGroup, lParentID, " + stickyColumn +
			" FROM Main WHERE Main.lID = ? AND (" + filter + ")");
		target.Bind(1, targetId);
		if (!target.Next() || (inGroup && target.Int(1) != parentId))
			return {};
		if (target.IsNull(2))
			throw std::runtime_error("Clip has no sticky order; database normalization is required");
		isGroup = target.Int(0);
		sticky = target.Double(2) != InvalidSticky;
	}

	std::string partition = "Main." + stickyColumn + (sticky ? " <> " : " = ") + "-2147483647";
	if (!sticky)
		partition += " AND Main.bIsGroup = " + std::to_string(isGroup);
	if (inGroup)
		partition += " AND Main.lParentID = " + std::to_string(parentId);
	const std::string primaryColumn = sticky ? stickyColumn : orderColumn;
	int neighborId = 0;
	{
		// Window adjacency preserves all secondary keys when primary values tie.
		Statement neighbor(database, "SELECT neighborId FROM (SELECT Main.lID, " +
			std::string(moveUp ? "LAG" : "LEAD") + "(Main.lID) OVER (ORDER BY " + sort +
			") AS neighborId FROM Main WHERE (" + filter + ") AND " + partition + ") WHERE lID = ?");
		neighbor.Bind(1, targetId);
		if (!neighbor.Next() || neighbor.IsNull(0))
			return {};
		neighborId = neighbor.Int(0);
	}
	// A selected neighbor at the partition boundary must not be crossed.
	if (selectedIds.count(neighborId) != 0)
		return {};

	double targetOrder = 0;
	double neighborOrder = 0;
	bool reindex = false;
	{
		Statement endpoints(database, "SELECT Main.lID, Main." + primaryColumn +
			" FROM Main WHERE Main.lID IN (?, ?)");
		endpoints.Bind(1, targetId);
		endpoints.Bind(2, neighborId);
		while (endpoints.Next())
		{
			double value = endpoints.Double(1);
			reindex = reindex || endpoints.IsNull(1) || !std::isfinite(value);
			if (endpoints.Int(0) == targetId)
				targetOrder = value;
			else
				neighborOrder = value;
		}
	}
	{
		Statement duplicates(database, "SELECT 1 FROM Main WHERE " + partition +
			" AND Main." + primaryColumn + " IN (?, ?) GROUP BY Main." + primaryColumn +
			" HAVING COUNT(*) > 1 LIMIT 1");
		duplicates.Bind(1, targetOrder);
		duplicates.Bind(2, neighborOrder);
		reindex = duplicates.Next() || reindex;
	}

	Statement update(database, "UPDATE Main SET " + primaryColumn + " = ? WHERE lID = ?");
	const auto writeOrder = [&](int id, double value)
	{
		update.Bind(1, value);
		update.Bind(2, id);
		update.Next();
		if (sqlite3_changes(database) != 1)
			throw std::runtime_error("Ordering update did not affect exactly one clip");
		update.Reset();
	};
	if (reindex)
	{
		std::vector<int> ids;
		{
			Statement original(database, "SELECT Main.lID FROM Main WHERE " + partition + " ORDER BY " + sort);
			while (original.Next())
				ids.push_back(original.Int(0));
		}
		if (static_cast<double>(ids.size()) > 9007199254740991.0)
			throw std::runtime_error("Too many clips for distinct finite order values");
		for (size_t index = 0; index < ids.size(); ++index)
		{
			// Positive integers preserve sticky membership and avoid the sentinel.
			double value = static_cast<double>(ids.size() - index);
			writeOrder(ids[index], value);
			if (ids[index] == targetId)
				targetOrder = value;
			if (ids[index] == neighborId)
				neighborOrder = value;
		}
	}
	writeOrder(targetId, neighborOrder);
	writeOrder(neighborId, targetOrder);
	return { true, sticky, neighborOrder };
}

inline MoveResult MoveSelection(sqlite3* database, const std::vector<int>& targetIds, int parentId,
	const std::string& visibleFilter, bool moveUp)
{
	Transaction transaction(database);
	const std::unordered_set<int> selectedIds(targetIds.begin(), targetIds.end());
	if (selectedIds.empty())
		return {};
	const bool inGroup = parentId >= 0;
	const std::string orderColumn = inGroup ? "clipGroupOrder" : "clipOrder";
	const std::string stickyColumn = inGroup ? "stickyClipGroupOrder" : "stickyClipOrder";
	const std::string filter = visibleFilter.empty() ? "1" : visibleFilter;
	const std::string sort = "Main." + stickyColumn + " DESC, Main.bIsGroup ASC, Main." +
		orderColumn + " DESC, Main.lID ASC";
	// Capture view order before any swaps or reindexing, independent of caller order.
	std::vector<int> orderedIds;
	{
		Statement selected(database, "SELECT Main.lID FROM Main WHERE (" + filter + ")" +
			(inGroup ? " AND Main.lParentID = " + std::to_string(parentId) : "") + " ORDER BY " + sort);
		while (selected.Next())
		{
			if (selectedIds.count(selected.Int(0)) != 0)
				orderedIds.push_back(selected.Int(0));
		}
	}
	MoveResult result;
	for (size_t index = 0; index < orderedIds.size(); ++index)
	{
		const int targetId = orderedIds[moveUp ? index : orderedIds.size() - index - 1];
		const MoveResult moved = MoveInTransaction(database, targetId, parentId, filter, sort, moveUp, selectedIds);
		if (moved.moved)
			result = moved;
	}
	if (result.moved)
		transaction.Commit();
	return result;
}

inline MoveResult Move(sqlite3* database, int targetId, int parentId,
	const std::string& visibleFilter, bool moveUp)
{
	return MoveSelection(database, { targetId }, parentId, visibleFilter, moveUp);
}

inline void UpgradeSortSchema(sqlite3* database)
{
	Transaction transaction(database);
	bool converted = false;
	{
		Statement marker(database, "SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' "
			"AND name COLLATE NOCASE IN ('Main_NoGroup', 'Main_TopLevelParentID', 'Main_TopLevel', 'Main_InGroup2')");
		marker.Next();
		converted = marker.Int(0) != 0;
	}
	Execute(database, "UPDATE Main SET stickyClipOrder = -2147483647 WHERE stickyClipOrder IS NULL");
	Execute(database, "UPDATE Main SET stickyClipGroupOrder = -2147483647 WHERE stickyClipGroupOrder IS NULL");
	if (!converted)
	{
		Execute(database, "UPDATE Main SET stickyClipOrder = -2147483647 WHERE stickyClipOrder = 0");
		Execute(database, "UPDATE Main SET stickyClipGroupOrder = -2147483647 WHERE stickyClipGroupOrder = 0");
	}
	Execute(database, "CREATE INDEX IF NOT EXISTS Data_ParentId_Format ON Data(lParentID COLLATE BINARY ASC, strClipBoardFormat COLLATE NOCASE ASC)");
	Execute(database, "CREATE INDEX IF NOT EXISTS Main_TopLevelParentID ON Main(lParentId ASC, stickyClipOrder DESC, bIsGroup ASC, clipOrder DESC)");
	Execute(database, "CREATE INDEX IF NOT EXISTS Main_TopLevel ON Main(stickyClipOrder DESC, bIsGroup ASC, clipOrder DESC)");
	Execute(database, "CREATE INDEX IF NOT EXISTS Main_InGroup2 ON Main(lParentId ASC, stickyClipGroupOrder DESC, bIsGroup ASC, clipGroupOrder DESC)");
	Execute(database, "DROP INDEX IF EXISTS Main_NoGroup");
	Execute(database, "DROP INDEX IF EXISTS Main_InGroup");
	transaction.Commit();
}

inline void Optimize(sqlite3* database)
{
	ConnectionLock connectionLock(database);
	if (!sqlite3_get_autocommit(database))
		throw std::runtime_error("Statistics maintenance rejected while another SQLite transaction is active");
	Execute(database, "PRAGMA optimize=0x10002");
}
}
