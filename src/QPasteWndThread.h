#pragma once
#include "EventThread.h"
#include "sqlite/CppSQLite3.h"

class CQPasteWndThread: public CEventThread
{
public:
    CQPasteWndThread(void);
    ~CQPasteWndThread(void);
	void StopAndWait();

	enum ListUpdate
	{
		RowsLoaded = -1,
		FirstPageLoaded = -2,
		SelectionReady = -3,
		ReloadAccelerators = -4,
		ClearAccelerators = -5
	};

    enum eCQPasteWndThreadEvents
    {
		LOAD_ACCELERATORS, 
		UNLOAD_ACCELERATORS, 
		LOAD_ITEMS, 
		LOAD_EXTRA_DATA, 

        ECQPASTEWNDTHREADEVENTS_COUNT  //must be last

    };

    void FireLoadItems()
    {
        FireEvent(LOAD_ITEMS);
    }
    void FireLoadExtraData()
    {
        FireEvent(LOAD_EXTRA_DATA);
    }
    void FireLoadAccelerators()
    {
        FireEvent(LOAD_ACCELERATORS);
    }
    void FireUnloadAccelerators()
    {
        FireEvent(UNLOAD_ACCELERATORS);
    }

protected:
    virtual void OnEvent(int eventId, void *param);
    virtual void OnTimeOut(void *param);

    void OnLoadItems(void *param);
    void OnLoadExtraData(void *param);
    void OnLoadAccelerators(void *param);
    void OnUnloadAccelerators(void *param);

	CString EnumName(eCQPasteWndThreadEvents e);

};
