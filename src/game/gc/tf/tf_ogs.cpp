#include "cbase.h"
#include "tf_ogs.h"
#include "gcsdk\gclogger.h"
#include "tier1\utlvector.h"

using namespace GCSDK;

class CGCJobLogMatchEvent : public GCSDK::CGCJob
{
public:
	CGCJobLogMatchEvent( CGCBase *pGC, const CMatchEvent &event ) : GCSDK::CGCJob( pGC ), m_event( event ) {}

	virtual bool BYieldingRunGCJob()
	{
// @FD !FIXME!
//		CSchDOTAMatchEvents schMatchEvent;
//		schMatchEvent.m_rtime32Time = m_event.time();
//		schMatchEvent.m_unEventType = m_event.type();
//		uint32 cb = m_event.ByteSize();
//		CUtlVector< unsigned char > data( 0, cb );
//		data.EnsureCount( cb );
//		m_event.SerializeWithCachedSizesToArray( data.Base() );
//		schMatchEvent.SetVarDataField( schMatchEvent.m_rgubBuffer, data.Base(), data.Count() );
//
//		CSQLAccess sqlAccess( k_ESchemaCatalogOGS );
//		if(	!sqlAccess.BYieldingInsertRecord( &schMatchEvent ) )
//		{
//			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobLogMatchEvent type %d write failed.\n", m_event.type() );
//			return false;
//		}
//
//		return true;
	}

private:
	CMatchEvent m_event;
};

void OGSHelpers::LogMatchEvent( const CMatchEvent &event )
{
// @FD !FIXME!
//	if ( GGCBase()->IsOGSReady() )
//	{
//		CGCJobLogMatchEvent *pJob = new CGCJobLogMatchEvent( GGCTF(), event );
//		pJob->StartJob( NULL );
//	}
}
