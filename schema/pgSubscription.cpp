//////////////////////////////////////////////////////////////////////////
//
// pgAdmin III - PostgreSQL Tools
//
// Copyright (C) 2002 - 2016, The pgAdmin Development Team
// This software is released under the PostgreSQL Licence
//
// pgPublication.cpp - Subscription class
//
//////////////////////////////////////////////////////////////////////////

// wxWindows headers
#include <wx/wx.h>

// App headers
#include "pgAdmin3.h"
#include "utils/misc.h"
#include "schema/pgSubscription.h"


pgSubscription::pgSubscription(const wxString &newName)
	: pgDatabaseObject(subscriptionFactory, newName)
{
}

wxString pgSubscription::GetTranslatedMessage(int kindOfMessage) const
{
	wxString message = wxEmptyString;

	switch (kindOfMessage)
	{
		case RETRIEVINGDETAILS:
			message = _("Retrieving details on subscription");
			message += wxT(" ") + GetName();
			break;
		case REFRESHINGDETAILS:
			message = _("Refreshing subscription");
			message += wxT(" ") + GetName();
			break;
		case DROPINCLUDINGDEPS:
			message = wxString::Format(_("Are you sure you wish to drop subscription \"%s\" including all objects that depend on it?"),
			                           GetFullIdentifier().c_str());
			break;
		case DROPEXCLUDINGDEPS:
			message = wxString::Format(_("Are you sure you wish to drop subscription \"%s\"?"),
			                           GetFullIdentifier().c_str());
			break;
		case DROPCASCADETITLE:
			message = _("Drop subscription cascaded?");
			break;
		case DROPTITLE:
			message = _("Drop subscription?");
			break;
		case PROPERTIESREPORT:
			message = _("Subscription properties report");
			message += wxT(" - ") + GetName();
			break;
		case PROPERTIES:
			message = _("Subscription properties");
			break;
		case DDLREPORT:
			message = _("Subscription DDL report");
			message += wxT(" - ") + GetName();
			break;
		case DDL:
			message = _("Subscription DDL");
			break;
		case DEPENDENCIESREPORT:
			message = _("Subscription dependencies report");
			message += wxT(" - ") + GetName();
			break;
		case DEPENDENCIES:
			message = _("Subscription dependencies");
			break;
		case DEPENDENTSREPORT:
			message = _("Subscription dependents report");
			message += wxT(" - ") + GetName();
			break;
		case DEPENDENTS:
			message = _("Subscription dependents");
			break;
	}

	return message;
}

bool pgSubscription::DropObject(wxFrame *frame, ctlTree *browser, bool cascaded)
{
	wxString sql = wxT("DROP SUBSCRIPTION ") + GetQuotedIdentifier();
	if (cascaded)
		sql += wxT(" CASCADE");
	return GetDatabase()->ExecuteVoid(sql);
}


wxString pgSubscription::GetSql(ctlTree *browser)
{
	if (sql.IsNull())
	{
		sql = wxT("-- Subscription: ") + GetQuotedIdentifier() + wxT("\n\n")
		      + wxT("-- DROP SUBSCRIPTION ") + GetQuotedIdentifier() + wxT(";")
		      + wxT("\n\n CREATE SUBSCRIPTION ") + GetName()+wxT("\n");
	if (!GetServerName().IsEmpty())
		sql+=L"  SERVER " +(GetServerName())+wxT("\n");
	else 
		{
			if (GetConnInfo()=='*') iSetConnInfo("access denied");
			if (!GetConnInfo().IsEmpty())
			  sql+=wxT("  CONNECTION  E") + qtConnString(GetConnInfo())+wxT("\n");
		}
	sql+=wxT("  PUBLICATION ") + GetPubStr()+wxT("");
	sql += wxT("\n  WITH (") + GetStrOpt() + wxT(")");
	sql += wxT(";\n");
	}
	return sql;
}


void pgSubscription::ShowTreeDetail(ctlTree *browser, frmMain *form, ctlListView *properties, ctlSQLBox *sqlPane)
{
	if (properties)
	{
		CreateListColumns(properties);

		properties->AppendItem(_("Name"), GetName());
		properties->AppendItem(_("OID"), GetOid());
		properties->AppendItem(_("Owner"), GetOwner());
		properties->AppendItem(_("Publications"), GetPubStr());
		//properties->AppendYesNoItem(_("Relocatable?"), GetIsRelocatable());
		properties->AppendItem(_("Options"), GetStrOpt());
		properties->AppendItem(_("Comment"), firstLineOnly(GetComment()));
	}
}



pgObject *pgSubscription::Refresh(ctlTree *browser, const wxTreeItemId item)
{
	pgObject *language = 0;
	pgCollection *coll = browser->GetParentCollection(item);
	if (coll)
		language = subscriptionFactory.CreateObjects(coll, 0, wxT("\n  and oid=") + GetOidStr());

	return language;
}



pgObject *pgSubscriptionFactory::CreateObjects(pgCollection *collection, ctlTree *browser, const wxString &restriction)
{
	wxString sql;
	pgSubscription *subscription = 0;
	//bool superu=collection->GetDatabase()->GetConnection()->IsSuperuser();
	bool isaccess=true;
	if (restriction.IsEmpty()) isaccess=collection->GetDatabase()->ExecuteScalar("select has_table_privilege('pg_subscription','select')::text")=="true";
	OID db=collection->GetDatabase()->GetConnection()->GetDbOid();
	std::vector<wxString> opts= {   "enabled", "synchronous_commit","binary","streaming"  ,"two_phase","create_slot","disable_on_error","run_as_owner","password_required","origin","failover","retain_dead_tuples","max_retention_duration", "wal_receiver_timeout","slot_name"};
	std::vector<wxString> defopts= {"t"      ,"off"                ,"f",      "parallel"  ,"f"        ,"t"          ,"f"                ,"f"            ,"t"               ,"any"   ,"f"        ,"f"                ,"0"                     ,"-1"                 ,""};
	sql=R"(select  s.oid,s.subname,pg_get_userbyid(s.subowner) AS "owner"
	,s.subenabled enabled
	,s.subslotname slot_name
	,s.subsynccommit synchronous_commit
	,s.subpublications
	,case when s.subslotname  is null and s.subenabled=false then
		  false
		  else
		  true
	end create_slot
	,obj_description(s.oid,'pg_subscription') as comment
	, case when pg_get_userbyid(s.subowner)=current_user or current_setting('is_superuser')='on' then
	       s.subconninfo
		   else
		   '*'
	end subconninfo
	)";
	if (collection->GetDatabase()->BackendMinimumVersion(14, 0)) {
		sql+=R"(
	,s.subbinary AS binary -- pg13
	,CASE s.substream::char
    WHEN 'f' THEN 'off'
    WHEN 't' THEN 'on'
    WHEN 'p' THEN 'parallel'
   END streaming --pg14-15
)";
	}
	if (collection->GetDatabase()->BackendMinimumVersion(15, 0)) {
		sql+=R"(
   ,CASE s.subtwophasestate
   WHEN 'd' THEN 'f'
   WHEN 'e' THEN 't'
   WHEN 'p' THEN 't'
   END two_phase
   ,s.subdisableonerr disable_on_error
)";
	}
	if (collection->GetDatabase()->BackendMinimumVersion(16, 0)) {
		sql+=R"(,s.subpasswordrequired password_required
   		,s.subrunasowner run_as_owner
		,s.suborigin origin
		)";
	}
	if (collection->GetDatabase()->BackendMinimumVersion(17, 0)) {
		sql+=R"(,s.subfailover failover
		)";
	}
	if (collection->GetDatabase()->BackendMinimumVersion(19, 0)) {
		sql+=R"(,s.subretaindeadtuples retain_dead_tuples,(select srvname from pg_foreign_server f where f.oid=s.subserver) srvname
		,s.submaxretention max_retention_duration
		,s.subwalrcvtimeout wal_receiver_timeout
		)";
	}
	sql += wxT(" from pg_subscription s where s.subdbid=" )
		  +NumToStr(db)+ wxT("\n")
	      + restriction + wxT("\n");

	if (isaccess) {
		pgSet* subscriptions = collection->GetDatabase()->ExecuteSet(sql);
		if (subscriptions)
		{
			bool isless18=!collection->GetDatabase()->BackendMinimumVersion(18, 0);
			while (!subscriptions->Eof())
			{
				wxString tmp;
				tmp = subscriptions->GetVal(wxT("subpublications"));
				tmp.Replace(wxT("{"), wxT(""));
				tmp.Replace(wxT("}"), wxT(""));
				wxString name=subscriptions->GetVal(wxT("subname"));
				subscription = new pgSubscription(name);
				subscription->iSetDatabase(collection->GetDatabase());
				subscription->iSetOid(subscriptions->GetOid(wxT("oid")));
				subscription->iSetOwner(subscriptions->GetVal(wxT("owner")));
				subscription->iSetPubStr(tmp);
				subscription->iSetConnInfo(subscriptions->GetVal(wxT("subconninfo")));
				wxString slotname=subscriptions->GetVal(wxT("slot_name"));
				subscription->iSetSlotName(slotname);
				subscription->iSetComment(subscriptions->GetVal(wxT("comment")));
				if (collection->GetDatabase()->BackendMinimumVersion(19, 0))
					subscription->iSetServerName(subscriptions->GetVal(wxT("srvname")));
				std::map<wxString,wxString> mopts;
				for(size_t i=0;i<opts.size();i++ ) {
					const wxString optname=opts[i];
					wxString val;
					if (subscriptions->HasColumn(optname)) {
						val=subscriptions->GetVal(optname);
						wxString defval=defopts[i];
						if (optname=="streaming" && isless18) {
							defval="off";
						}
						if (optname=="slot_name") {
							if (!slotname.IsEmpty())  mopts["slot_name"]="'"+slotname+"'";
									else  mopts["slot_name"]="NONE";
							continue;
						}
						if (val==defval) continue;
						wxString qt='\'';
						if (optname=="max_retention_duration"||optname=="wal_receiver_timeout" )  qt.Clear();
						if (defval=='f') val="true";
							else {
									if (defval=='t') val="false";
										else val=qt+val+qt;
							}
						mopts[optname]=val;
					}
				}
				wxString stropt;
				int n=0;
				for(size_t i=0;i<opts.size();i++ ) {
					const wxString optname=opts[i];
					wxString val=mopts[optname];
					if (val.IsEmpty()) continue;
					if (!stropt.IsEmpty()) stropt+=", ";
					n++;
					if (n % 4 == 0) stropt+="\n        ";
					stropt+=optname+" = "+val;
					if (optname=="create_slot" && val == "false") { stropt="connect = false, "+stropt; }
				}
				if (!stropt.IsEmpty()) subscription->iSetStrOpt(stropt);

				if (browser)
				{
					browser->AppendObject(collection, subscription);

					subscriptions->MoveNext();
				}
				else
					break;
			}

			delete subscriptions;
		}
	}
	return subscription;
}


/////////////////////////////

pgSubscriptionCollection::pgSubscriptionCollection(pgaFactory *factory, pgDatabase *db)
	: pgDatabaseObjCollection(factory, db)
{
}


wxString pgSubscriptionCollection::GetTranslatedMessage(int kindOfMessage) const
{
	wxString message = wxEmptyString;

	switch (kindOfMessage)
	{
		case RETRIEVINGDETAILS:
			message = _("Retrieving details on subscriptions");
			break;
		case REFRESHINGDETAILS:
			message = _("Refreshing subscriptions");
			break;
		case OBJECTSLISTREPORT:
			message = _("Subscriptions list report");
			break;
	}

	return message;
}

///////////////////////////////////////////////////

#include "images/extension.pngc"
#include "images/extension-sm.pngc"
#include "images/extensions.pngc"
#include "images/slsubscription.pngc"
#include "images/slsubscriptions.pngc"

pgSubscriptionFactory::pgSubscriptionFactory()
	: pgDatabaseObjFactory(__("Subscription"), __("New Subscription..."), __("Create a new Subscription."), extension_png_img, extension_sm_png_img)
{
}


pgCollection *pgSubscriptionFactory::CreateCollection(pgObject *obj)
{
	return new pgSubscriptionCollection(GetCollectionFactory(), (pgDatabase *)obj);
}
dlgProperty *pgSubscriptionFactory::CreateDialog(frmMain *frame, pgObject *node, pgObject *parent)
{
	return NULL;
}

pgSubscriptionFactory subscriptionFactory;
static pgaCollectionFactory cf(&subscriptionFactory, __("Subscriptions"), slsubscriptions_png_img);
