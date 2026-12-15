#include "ListQueryBuilder.h"
#include "ClipDuplicate.h"
#include "sqlite/sqlite3mc_amalgamation.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace ListQuery;

static sqlite3* db;

// 测试数据和查询均为 ASCII，避免依赖 Windows 的 wchar_t 宽度。
static std::vector<int> Query(const std::wstring& sql)
{
	std::vector<int> ids;
	const auto collect = [](void* rows, int, char** values, char**) {
		static_cast<std::vector<int>*>(rows)->push_back(std::atoi(values[0]));
		return 0;
	};
	const std::string text(sql.begin(), sql.end());
	if (sqlite3_exec(db, text.c_str(), collect, &ids, nullptr) != SQLITE_OK)
	{
		std::fprintf(stderr, "%s\n%s\n", sqlite3_errmsg(db), text.c_str());
		std::abort();
	}
	return ids;
}

static void Expect(const BaseView& view, const std::vector<int>& ids)
{
	const auto sql = L"SELECT lID FROM Main WHERE " + view.filter + L" ORDER BY " + view.sort;
	assert(Query(sql) == ids);
	for (size_t i = 0; i < ids.size(); ++i)
	{
		assert(Query(sql + L" LIMIT 1 OFFSET " + std::to_wstring(i)) == std::vector<int>{ids[i]});
		const auto selection = BuildSelectionSql(view.filter, {ids[i]}, view.sort);
		assert(Query(selection) == std::vector<int>{static_cast<int>(i)});
		assert(Query(L"SELECT lID FROM (" + selection + L")") == std::vector<int>{ids[i]});
	}
}

static void TestCachedOrder()
{
	struct Row
	{
		int m_lID;
		bool m_bIsGroup;
		double m_stickyClipOrder, m_clipOrder, m_stickyClipGroupOrder, m_clipGroupOrder;
	};
	std::vector<Row> rows = {
		{12,true,-2147483647,NullOrder,2,0}, {3,false,-2147483647,10,1,1},
		{7,true,2,NullOrder,1,10}, {11,true,-2147483647,-2,2,0},
		{8,false,2,3,1,1}, {1,false,-2147483647,10,1,3}
	};
	const auto check = [&](bool grouped, const std::vector<int>& expected) {
		std::sort(rows.begin(), rows.end(), [grouped](const Row& a, const Row& b) {
			return RowBefore(a, b, grouped);
		});
		std::vector<int> actual;
		for (const auto& row : rows)
			actual.push_back(row.m_lID);
		assert(actual == expected);
	};
	check(false, {8,7,1,3,11,12});
	check(true, {11,12,1,3,8,7});
	assert(CanSortCache(rows, 6));
	assert(!CanSortCache(rows, 7));
	rows[2].m_lID = -1;
	assert(!CanSortCache(rows, 6));
}

int main()
{
	TestCachedOrder();
	double value = 0;
	assert(PlanMove(2, -1, 10, 14, true, false, value) == Move::Update && value == 12);
	assert(PlanMove(2, -1, 10, 6, false, false, value) == Move::Update && value == 8);
	assert(PlanMove(2, -1, 10, 10, false, false, value) == Move::Renumber);
	assert(PlanMove(2, -1, 1.5, 1.5000000000000002, true, false, value) == Move::Renumber);
	assert(PlanMove(2, -1, 0, 1, false, false, value) == Move::Renumber);
	assert(PlanMove(2, -1, 1, std::nullopt, false, true, value) == Move::Renumber);
	assert(PlanMove(2, -1, 1, std::nullopt, false, false, value) == Move::Update && value == 0);
	assert(PlanMove(2, -1, NullOrder, std::nullopt, false, false, value) == Move::Renumber);
	assert(PlanMove(2, -1, 9007199254740992.0, std::nullopt, true, false, value) == Move::Renumber);
	assert(sqlite3_open(":memory:", &db) == SQLITE_OK);
	Query(L"CREATE TABLE Main(lID INTEGER PRIMARY KEY, CRC INTEGER, bIsGroup INTEGER, clipOrder REAL);"
		L"INSERT INTO Main VALUES (3,-9,0,2),(4,-9,1,1),(7,-9,0,5),(8,0,0,6)");
	assert(Query(ClipDuplicate::CandidateSql(-9, -1)) == std::vector<int>({3,7}));
	assert(Query(ClipDuplicate::CandidateSql(-9, 7)) == std::vector<int>{7});
	assert(Query(ClipDuplicate::CandidateSql(-9, 8)).empty());
	assert(Query(ClipDuplicate::CandidateSql(0, 8)) == std::vector<int>{8});
	Query(L"CREATE TABLE Data(lID INTEGER PRIMARY KEY AUTOINCREMENT, lParentID INTEGER);"
		L"INSERT INTO Data VALUES(4294967296,7),(4294967297,7)");
	Query(L"UPDATE Main SET clipOrder = 11.500000238418579 WHERE lID = 3");
	const auto update = ClipDuplicate::UpdateOrderSql(7, -9, 2, 4294967297LL);
	assert(Query(update) == std::vector<int>{7});
	assert(Query(L"SELECT lID FROM Main WHERE clipOrder = 12.500000238418579") == std::vector<int>{7});
	Query(L"DELETE FROM Data WHERE lID = 4294967296");
	assert(Query(update).empty());
	Query(L"INSERT INTO Data(lParentID) VALUES(7)");
	assert(Query(update).empty());
	Query(L"INSERT INTO Data(lParentID) VALUES(7)");
	assert(Query(update).empty());
	Query(L"DELETE FROM Main WHERE lID = 7");
	assert(Query(update).empty());
	assert(Query(ClipDuplicate::CandidateSql(-9, 7)).empty());
	Query(L"DROP TABLE Main");
	Query(L"CREATE TABLE Main(lID INTEGER PRIMARY KEY, bIsGroup, lParentID, lDontAutoDelete, "
		L"stickyClipOrder REAL, clipOrder REAL, stickyClipGroupOrder REAL, clipGroupOrder REAL);"
		L"INSERT INTO Main VALUES (1,0,-1,1,-2147483647,10,-2147483647,8),"
		L"(4,0,-1,1,-2147483647,10,-2147483647,4),(3,0,-1,0,-2147483647,10,-2147483647,4),"
		L"(7,1,-1,0,2,NULL,-2147483647,NULL),(8,0,-1,0,2,3,-2147483647,0),"
		L"(5,0,7,1,-2147483647,20,-2147483647,1.5),(6,0,7,1,-2147483647,19,-2147483647,1.5),"
		L"(9,0,7,0,-2147483647,17,-2147483647,1.5000000000000002),"
		L"(10,0,7,0,-2147483647,16,-2147483647,0);"
		L"ALTER TABLE Main ADD mText TEXT; ALTER TABLE Main ADD lShortCut INTEGER;"
		L"ALTER TABLE Main ADD QuickPasteText TEXT; ALTER TABLE Main ADD lDate INTEGER;"
		L"ALTER TABLE Main ADD lastPasteDate INTEGER");
	const auto mainView = BaseViewSql(false, -1, false, true);
	const auto group = BaseViewSql(false, 7, true, true);
	Expect(mainView, {8,7,1,3,4});
	Expect(group, {9,5,6,10});
	Expect(BaseViewSql(true, 7, true, true), {5,6,1,4});
	assert(Query(BuildSelectionSql(group.filter, {1}, group.sort)).empty());
	assert(Query(MoveNeighborsSql(mainView.filter, 4, false, false, true)) == std::vector<int>({3,1}));
	assert(Query(MoveNeighborsSql(mainView.filter, 1, false, false, false)) == std::vector<int>({3,4}));
	assert(Query(MoveNeighborsSql(mainView.filter, 1, false, false, true)).empty());
	// 选中最前面的 1、3 一起上移。第一行无法再上移，第二行不能越过它。
	const auto above = Query(MoveNeighborsSql(mainView.filter, 3, false, false, true));
	const auto below = Query(MoveNeighborsSql(mainView.filter, 3, false, false, false));
	assert(above.size() == 1 && PlanMove(above[0], 1, 10, std::nullopt, true, false, value) == Move::Skip);
	assert(below.size() == 1 && PlanMove(below[0], 4, 10, std::nullopt, false, false, value) == Move::Skip);
	assert(Query(MoveNeighborsSql(mainView.filter, 7, false, true, true)) == std::vector<int>{8});
	assert(Query(MoveNeighborsSql(group.filter, 6, true, false, true)) == std::vector<int>({5,9}));
	Query(RenumberMoveSql(-1, false, 4, 3, true));
	Expect(mainView, {8,7,1,4,3});
	// 置顶项 8 的原普通顺序为 3，应继续排在其他剪贴项之后。
	assert(Query(L"SELECT lID FROM Main WHERE bIsGroup = 0 ORDER BY clipOrder DESC, lID") ==
		std::vector<int>({5,6,9,10,1,4,3,8}));
	assert(Query(BuildSelectionSql(mainView.filter, {3,4}, mainView.sort)) == std::vector<int>({3,4}));
	assert(Query(BuildSelectionSql(group.filter, {3,5}, group.sort)) == std::vector<int>{1});
	assert(Query(BuildSelectionSql(group.filter, {10}, group.sort)) == std::vector<int>{3});
	assert(Query(MoveEdgeSql(mainView.filter, 4, false, false, true)) == std::vector<int>{1});
	assert(Query(MoveEdgeSql(mainView.filter, 4, false, false, false)) == std::vector<int>{3});
	Query(RenumberMoveSql(7, false, 6, 5, true));
	Expect(group, {9,6,5,10});
	Query(RenumberMoveSql(7, false, 6, 5, false));
	Expect(group, {9,5,6,10});
	Query(RenumberMoveSql(-1, true, 7, 8, true));
	Expect(mainView, {7,8,1,4,3});
	Query(L"INSERT INTO Main(lID,bIsGroup,lParentID,lDontAutoDelete,stickyClipOrder,clipOrder,stickyClipGroupOrder,clipGroupOrder) "
		L"VALUES (11,1,-1,0,-2147483647,NULL,-2147483647,NULL),"
		L"(12,1,-1,0,-2147483647,NULL,-2147483647,NULL)");
	assert(Query(MoveNeighborsSql(mainView.filter, 12, false, false, true)) == std::vector<int>{11});
	assert(Query(MoveEdgeSql(mainView.filter, 11, false, false, false)) == std::vector<int>{12});
	Query(RenumberMoveSql(-1, false, 12, 11, true));
	Expect(mainView, {7,8,1,4,3,12,11});
	assert(sqlite3_close(db) == SQLITE_OK);
	std::puts("clip order SQL passed");
}
