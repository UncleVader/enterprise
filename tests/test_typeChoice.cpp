// =============================================================================
// Which type, of several a field may hold (ibTypeControlFactory::ShowSelectType, "Select data type").
//
// The person picks the type before the value: an object's reference is offered by the object's title, in their words
// and not the application's (CatalogRef.Garages), as the window of what is generated names it; a type with no object
// behind it keeps its own name.
// =============================================================================

#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include <wx/init.h>

#include "backend/appData.h"
#include "backend/databaseLayer/connectionPool.h"
#include "backend/databaseLayer/sqllite/sqliteDatabaseLayer.h"
#include "backend/metaCollection/metaObject.h"
#include "backend/metadataApplication.h"
#include "backend/objCtor.h"
#include "backend/session/session.h"
#include "backend/session/sessionRegistry.h"
#include "core/serialize/dataBuilder.h"
#include "frmserver/visualView/ctrl/typeControl.h"
#include "protocol/protocol.h"
#include "framedSession.h"   // KeyFrame, FramedSession

namespace {

// THE PERSON: reads the captions offered and takes the last of them.
struct PickingFrame : KeyFrame {
	using KeyFrame::KeyFrame;
	std::vector<ibString> m_offered;

protected:
	bool DoRequest(const ibDataNode& request, ibDataNode& response) override {
		for (const ibDataNode& item : request.Children()) {
			m_offered.push_back(item.GetValue<ibString>(ibProtocol::ibRequest::ibChoice::Caption));
			response.SetValue(ibProtocol::ibRequest::ibChoice::Id, item.GetValue<std::int32_t>(ibProtocol::ibRequest::ibChoice::Id));
		}
		return true;
	}
};

struct TypeChoice : ::testing::Test {
	wxInitializer m_wxInit;
	std::shared_ptr<ibDatabaseLayerSQLite> m_db;
	bool m_ownsApp = false;

	void SetUp() override {
		if (!m_wxInit.IsOk())
			GTEST_SKIP() << "wxBase init failed (no wxApp host)";
		if (ibApplicationInstance::Get() == nullptr) {
			if (!ibApplicationInstance::CreateAppDataEnv(ibRunMode::eFILE_MODE))
				GTEST_SKIP() << "appData env unavailable headless";
			m_ownsApp = true;
		}
		ibConnectionPool* const pool = ibApplicationInstance::GetConnectionPool();
		if (pool == nullptr)
			GTEST_SKIP() << "no connection pool after CreateAppDataEnv";
		m_db = std::make_shared<ibDatabaseLayerSQLite>();
		if (!m_db->Open(wxT(":memory:")))
			GTEST_SKIP() << "in-memory SQLite open failed";
		pool->Init(m_db, /*maxSize=*/1, /*minIdle=*/0);
		ibMetaDataApplicationStorage::CreateApplicationTable();
		ibMetaDataApplicationStorage::CreateApplicationSaveTable();
		ibMetaDataApplicationStorage::CreateApplicationSequence();
	}

	void TearDown() override {
		if (m_ownsApp && ibApplicationInstance::Get() != nullptr)
			ibApplicationInstance::DestroyAppDataEnv();
	}
};

} // namespace

TEST_F(TypeChoice, AnObjectsReferenceIsOfferedByItsTitle)
{
	ibSessionRegistry* const registry = ibApplicationInstance::GetSessionRegistry();
	ASSERT_NE(registry, nullptr);
	auto session = std::make_shared<FramedSession>(wxT("type-choice"), ibSessionKind::Studio);
	PickingFrame frame(registry->MintUnlisted(session));
	session->Attach(&frame);
	ibSessionScope scope(session.get());
	registry->NotifyAuthenticated(session.get());
	struct Leave {
		ibSessionRegistry* m_registry;
		ibSession* m_session;
		~Leave() { m_registry->NotifyDisconnect(m_session); }
	} leave{ registry, session.get() };

	ibMetaDataApplicationBase* const cfg = session->GetMetaData();
	ASSERT_NE(cfg, nullptr);
	if (cfg->IsOpen()) {
		ASSERT_TRUE(cfg->CloseDatabase(ibRuntimeRequest(forceCloseFlag)));
	}
	ibValueMetaObject* const garages = cfg->CreateMetaObject(g_metaCatalogCLSID, cfg->GetRootMetaObject(), false);
	ibValueMetaObject* const repairs = cfg->CreateMetaObject(g_metaCatalogCLSID, cfg->GetRootMetaObject(), false);
	ASSERT_TRUE(garages != nullptr && repairs != nullptr);
	cfg->RenameMetaObject(garages, wxT("Garages"));
	cfg->RenameMetaObject(repairs, wxT("RepairKinds"));
	garages->SetSynonym(wxT("Garages of the town"));
	repairs->SetSynonym(wxT("Kinds of repair"));
	ASSERT_TRUE(cfg->RunDatabase());

	const ibClassId ofGarage = reference_to_clsid(garages->GetAppMetaId(), clsid_metaclass(g_metaCatalogCLSID));
	const ibClassId ofRepair = reference_to_clsid(repairs->GetAppMetaId(), clsid_metaclass(g_metaCatalogCLSID));
	ibTypeDescription offered(g_valueStringCLSID);
	offered.AppendMetaType(ofGarage);
	offered.AppendMetaType(ofRepair);

	EXPECT_EQ(ibTypeControlFactory::ShowSelectType(cfg, offered), ofRepair);
	ASSERT_EQ(frame.m_offered.size(), 3u);
	EXPECT_EQ(frame.m_offered[0], ibString(wxT("String")));
	EXPECT_EQ(frame.m_offered[1], ibString(wxT("Garages of the town")));
	EXPECT_EQ(frame.m_offered[2], ibString(wxT("Kinds of repair")));
}
