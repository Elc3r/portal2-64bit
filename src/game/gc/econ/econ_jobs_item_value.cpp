//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with calculating item values from the trade history
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_jobs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: code for doing price estimation of items from trades
//-----------------------------------------------------------------------------

#include "mathlib/matrixmath.h"
#include "tier1/sparsematrix.h"

template <typename T>
class CDefLess
{
public:
	CDefLess() {}
	CDefLess( int i ) {}
	inline bool operator()( const T &lhs, const T &rhs ) const { return ( lhs < rhs );	}
	inline bool operator!() const { return false; }
};

struct TradeItemAndQuality_t
{
	int defIndex, eQuality;
	bool operator<( const TradeItemAndQuality_t &rhs) const 
	{ 
		if ( defIndex == rhs.defIndex )
			return eQuality < rhs.eQuality;
		return defIndex < rhs.defIndex;
	}
};

// work out what the item we're solving for is (the crate key)
static const int k_nCrateKeyDefIndex = 5021;
static const int k_nCraftBar1DefIndex = 5000;
static const int k_nCraftBar2DefIndex = 5001;
static const int k_nCraftBar3DefIndex = 5002;
// the value of a crate key
static const float k_flCrateKeyValue = 2.50f;

//-----------------------------------------------------------------------------
// Purpose: utilities class that wrap trades as a matrix
//-----------------------------------------------------------------------------
class CTrade
{
public:
	float m_flValue;
	uint32 m_nTimestamp;
	uint32 m_nOwnerID;
	uint32 m_nTargetID;

	CTrade()
	{
		Init( 0, 0, 0 );
	}

	void Init( uint32 nTimestamp, uint32 nOwnerID, uint32 nTargetID )
	{
		m_vecEntries.RemoveAll();
		m_nTimestamp = nTimestamp;
		m_nOwnerID = nOwnerID;
		m_nTargetID = nTargetID;
		m_flValue = 0.0f;
	}

	struct Entry_t { int defIndex; int eQuality; float flValue; };
	CUtlVector<Entry_t> m_vecEntries;

	void AddEntry( int defIndex, int eQuality, float flValue )
	{
		bool bFound = false;
		FOR_EACH_VEC( m_vecEntries, i )
		{
			if ( m_vecEntries[i].defIndex == defIndex && m_vecEntries[i].eQuality == eQuality )
			{
				m_vecEntries[i].flValue += flValue;
				bFound = true;
				break;
			}
		}

		if ( !bFound )
		{
			Entry_t entry = { defIndex, eQuality, flValue };
			m_vecEntries.AddToTail( entry );
		}
	}

	void AddValue( float flValue )
	{
		// note that it's negative, because it's moved to the right hand side of the equation we're solving for
		m_flValue -= flValue;
	}

	void MakePositive()
	{
		if ( m_flValue < 0.0f )
		{
			FlipSigns();
		}
	}

	void FlipSigns()
	{
		FOR_EACH_VEC( m_vecEntries, i )
		{
			m_vecEntries[i].flValue *= -1.0f;
		}
		m_flValue *= -1.0f;
	}

	bool IsCompleteTrade() const
	{
		bool bTradeHasGive = false;
		bool bTradeHasReceive = false;

		// we're a complete trade if we have both a give and a receive
		if ( m_flValue < 0.0f )
			bTradeHasGive = true;
		else if ( m_flValue > 0.0f )
			bTradeHasReceive = true;

		FOR_EACH_VEC( m_vecEntries, i )
		{
			if ( m_vecEntries[i].flValue > 0.0f )
				bTradeHasGive = true;
			else if ( m_vecEntries[i].flValue < 0.0f )
				bTradeHasReceive = true;
		}

		return bTradeHasGive && bTradeHasReceive;
	}
};


//-----------------------------------------------------------------------------
// Purpose: utilities class that wrap trades as a matrix
//-----------------------------------------------------------------------------
class CTradeMatrix
{
public:
	CTradeMatrix()
	{
		m_mapTradeIndexToValue.SetLessFunc( DefLessFunc(int) );
	}

	void AddTrade( const CTrade &trade )
	{
		int iTrade = m_vecTrades.AddToTail();

		FOR_EACH_VEC( trade.m_vecEntries, i )
		{
			const CTrade::Entry_t &entry = trade.m_vecEntries[i];

			// map the item to a column
			TradeItemAndQuality_t item = { entry.defIndex, entry.eQuality };
			int iColumn = m_treeItemTypes.Find( item );
			if ( iColumn == m_treeItemTypes.InvalidIndex() )
				iColumn = m_treeItemTypes.Insert( item );

			// map the column to an entry
			TradeEntry_t search = { iColumn, entry.flValue };
			int iVec = m_vecTrades[iTrade].m_vecTradeEntries.Find( search );
			if ( iVec == -1 )
				m_vecTrades[iTrade].m_vecTradeEntries.Insert( search );
			else
				m_vecTrades[iTrade].m_vecTradeEntries[iVec].m_flValue += entry.flValue;

/*
			if ( entry.defIndex == 145 )
				Msg( "adding heavy hair to trade %d, column %d, trade value %.2f\n", iTrade, iColumn, trade.m_flValue );
*/
		}

		if ( trade.m_flValue != 0.0f )
			m_mapTradeIndexToValue.Insert( iTrade, trade.m_flValue );
	}

	void GetItemFromColumn( int iColumn, int *pDefIndex, int *pQuality )
	{
		*pDefIndex = m_treeItemTypes[iColumn].defIndex;
		*pQuality = m_treeItemTypes[iColumn].eQuality;
	}

	void MakeSparseMatrix( CSparseMatrix &matrix, CUtlVector<int> &vecVolumes )
	{
		matrix.SetDimensions( m_vecTrades.Count(), m_treeItemTypes.Count() );
		vecVolumes.SetSize( m_treeItemTypes.Count() );
		memset( vecVolumes.Base(), 0, sizeof(int) * vecVolumes.Count() );

		// we want to full the sparse matrix in from top to bottom, left to right
		// row-by-row addition
		for ( int i = 0; i < m_vecTrades.Count(); i++ )
		{
			const Trade_t &trade = m_vecTrades[i];
			for ( int j = 0; j < trade.m_vecTradeEntries.Count(); j++ )
			{
				// these trade entries should already be sorted from lowest to highest column,
				// so we can just use the fast matrix AppendElement()
				const TradeEntry_t &tradeEntry = trade.m_vecTradeEntries[j] ;
				matrix.AppendElement( i, tradeEntry.m_iColumn, tradeEntry.m_flValue );

				// keep track of trade volumes of each item
				vecVolumes[tradeEntry.m_iColumn] += (int)abs( tradeEntry.m_flValue );
			}
		}
		matrix.FinishedAppending();

	}

	const CUtlMap<int, float, int> &GetMapTradeIndexToValue() const { return m_mapTradeIndexToValue; }

private:
	// each row represents a single trade
	struct TradeEntry_t
	{
		int m_iColumn;
		float m_flValue;
	};

	// sort function for trading
	class TradeEntryLess_t
	{
	public:
		bool Less( const TradeEntry_t &src1, const TradeEntry_t &src2, void *pCtx )
		{
			return src1.m_iColumn < src2.m_iColumn;
		}
	};

	struct Trade_t
	{
		CUtlSortVector<TradeEntry_t, TradeEntryLess_t> m_vecTradeEntries;
		
	};
	CCopyableUtlVector<Trade_t> m_vecTrades;
	CUtlRBTree<TradeItemAndQuality_t, int, CDefLess<TradeItemAndQuality_t> > m_treeItemTypes;

	CUtlMap<int, float, int> m_mapTradeIndexToValue;
};


/// CVariableMatrix is a matrix which compresses each row individually, not storing the zeros.  NOte,
/// that while you can randomly set any element in a CVariableMatrix, you really want to do it top to
/// bottom or you will have bad perf as data is moved around to insert new elements.
class CVariableMatrix
{
	CUtlVectorFixedGrowable<float, 128> m_storage;
	int m_nNumRows;
	int m_nNumCols;

public:
	FORCEINLINE float Element( int nRow, int nCol ) const { 	return m_storage[nCol + m_nNumCols * nRow]; }
	void SetElement( int nRow, int nCol, float flValue ) { m_storage[nCol + m_nNumCols * nRow] = flValue; };
	void SetDimensions( int nNumRows, int nNumCols ) { m_nNumRows = nNumRows; m_nNumCols = nNumCols; m_storage.SetCount( m_nNumCols * m_nNumRows ); }

	FORCEINLINE int Height( void ) const { return m_nNumRows; }
	FORCEINLINE int Width( void ) const { return m_nNumCols; }

	FORCEINLINE CVariableMatrix( void ) { };

	FORCEINLINE CVariableMatrix( int nNumRows, int nNumCols ) { SetDimensions( nNumRows, nNumCols ); }
};

//-----------------------------------------------------------------------------
// Purpose: job to calculate value of items
//-----------------------------------------------------------------------------
class CJobCalcItemValue : public GCSDK::CGCJob
{
public:
	CJobCalcItemValue( CGCBase *pGC ) : GCSDK::CGCJob( pGC ) {}

	struct SolverParams_t
	{
		SolverParams_t() : m_mapDefIndexToValue( DefLessFunc(int) ), m_mapItemTypeToValue( DefLessFunc(TradeItemAndQuality_t) ) {}

		CUtlMap<int, float> m_mapDefIndexToValue;	// what we're solving against
		bool m_bRequireValue;						// requires a value
		bool m_bFilterTrades;						// true if we should filter trades to the defined set
		bool m_bFilterTradesLoose;					// true if we should filter trades to having at least on item in the defined set
		CUtlVector<int> m_vecDefIndexsAllowedInTrade;	// looked at if we're filtering trades
		int m_nMinTrades;							// minimum number of trades need to include a trader in the set

		// resultant values
		CUtlMap<TradeItemAndQuality_t, float, int> m_mapItemTypeToValue;	// our solution
	};

	struct UserTrade_t
	{
		uint32 m_nUser1, m_nUser2;
		int m_nDefIndex, m_eQuality;
		int m_nAction;

		static bool LessFunc( const UserTrade_t &lhs, const UserTrade_t &rhs ) 
		{ 
			if ( lhs.m_nUser1 < rhs.m_nUser1 )
				return true;
			if ( lhs.m_nUser1 > rhs.m_nUser1 )
				return false;
			if ( lhs.m_nUser2 < rhs.m_nUser2 )
				return true;
			if ( lhs.m_nUser2 > rhs.m_nUser2 )
				return false;
			if ( lhs.m_nDefIndex < rhs.m_nDefIndex )
				return true;
			if ( lhs.m_nDefIndex > rhs.m_nDefIndex )
				return false;
			if ( lhs.m_eQuality < rhs.m_eQuality )
				return true;
			if ( lhs.m_eQuality > rhs.m_eQuality )
				return false;
			if ( lhs.m_nAction < rhs.m_nAction )
				return true;
			if ( lhs.m_nAction > rhs.m_nAction )
				return false;
			return false; 
		}

		static int SortFunc( const UserTrade_t *lhs, const UserTrade_t *rhs ) 
		{
			if ( LessFunc( *lhs, *rhs ) )
				return -1;
			else if ( LessFunc( *rhs, *lhs ) )
				return 1;
			return 0;
		}
	};

	virtual bool BYieldingRunGCJob()							
	{
		/*
		This operates against data I've imported from steamshadow
		Using the data import tool

		App440.ItemAudit -> App810.ItemAudit where Action=24 or Action=34
		App440.Item -> App810.Item

		I also added an index to the timestamp field of App810.ItemAudit, to make querying a lot faster
		*/
		static const uint32 nLastTimestamp = 1294304728 + 1; // our last sample in the database from the Jan6th snapshot
		const uint32 k_nSecondsPerDay = (24*60*60);

		uint32 nTimestampStart = nLastTimestamp - (7*k_nSecondsPerDay);
		uint32 nTimestampEnd = nLastTimestamp;

		// load the trades
		CUtlVector<UserTrade_t> vecUserTrades;
		YldLoadTradesFromSQL( vecUserTrades, nTimestampStart, nTimestampEnd );

		// calculate the values
		Msg( "item values from trades between %s and %s:\n", CRTime::Render( nTimestampStart ), CRTime::Render( nTimestampEnd ) );

		// first get metal values over the last two weeks
		SolverParams_t solver;
		solver.m_bRequireValue = true;
		solver.m_bFilterTrades = true;
		solver.m_bFilterTradesLoose = false;
		solver.m_nMinTrades = 3;
		solver.m_vecDefIndexsAllowedInTrade.AddToTail( k_nCraftBar1DefIndex );
		solver.m_vecDefIndexsAllowedInTrade.AddToTail( k_nCraftBar2DefIndex );
		solver.m_vecDefIndexsAllowedInTrade.AddToTail( k_nCraftBar3DefIndex );
		solver.m_mapDefIndexToValue.Insert( k_nCrateKeyDefIndex, k_flCrateKeyValue );
		CalculateItemValue( vecUserTrades, solver );

		// now use those metal values to query everything
		SolverParams_t solverAll;
		solverAll.m_bRequireValue = true;
		solverAll.m_bFilterTrades = false;
		solverAll.m_bFilterTradesLoose = false;
		solverAll.m_nMinTrades = 3;
		// get the hats with the L4D Hat (Vintage)
//		solverAll.m_bFilterTradesLoose = true;
//		solverAll.m_vecDefIndexsAllowedInTrade.AddToTail( 126 ); // 29  $7.09  L4D Hat (VINTAGE) (126)
		solverAll.m_mapDefIndexToValue.Insert( k_nCrateKeyDefIndex, k_flCrateKeyValue );
		FOR_EACH_MAP( solver.m_mapItemTypeToValue, iMap )
		{
			solverAll.m_mapDefIndexToValue.Insert( solver.m_mapItemTypeToValue.Key(iMap).defIndex, solver.m_mapItemTypeToValue[iMap] );
		}
		CalculateItemValue( vecUserTrades, solverAll );

		/*
		nTimestampStart = nTimestampEnd - (14*k_nSecondsPerDay);
		for ( int i = 0; i < 14; i++ )
		{
			YldQueryItems( nTimestampStart, nTimestampStart+k_nSecondsPerDay );
			nTimestampStart += k_nSecondsPerDay;
		}
		*/

		// now calculate trade volumes
		// insert each rarity in for the items with fixed value
		FOR_EACH_MAP_FAST( solverAll.m_mapDefIndexToValue, iMap )
		{
			for ( int i = 0; i < 10; i++ )
			{
				TradeItemAndQuality_t ti = { solverAll.m_mapDefIndexToValue.Key(iMap), i };
				solverAll.m_mapItemTypeToValue.Insert( ti, solverAll.m_mapItemTypeToValue[iMap] );
			}
		}
		double flValueTraded = CalculateTradeVolume( vecUserTrades, solverAll.m_mapItemTypeToValue );
		Msg( "total value of items traded: $%.2f\nf", (float)flValueTraded );
		return true;
	}

	double CalculateTradeVolume( CUtlVector<UserTrade_t> &vecUserTrades, CUtlMap<TradeItemAndQuality_t, float, int> &mapItemTypeToValue )
	{
		double flValue = 0.0f;
		FOR_EACH_VEC( vecUserTrades, i )
		{
			TradeItemAndQuality_t ti = { vecUserTrades[i].m_nDefIndex, vecUserTrades[i].m_eQuality };
			int iMap = mapItemTypeToValue.Find( ti );
			if ( iMap != mapItemTypeToValue.InvalidIndex() )
				flValue += max( 0.0f, mapItemTypeToValue[iMap] );
		}
		return flValue;
	}

	void BuildItemDescription( int defIndex, int quality, CUtlString &desc )
	{
		const char *pchName = "(unknown)";
		if ( GEconManager()->GetItemSchema()->GetItemDefinition( defIndex ) )
			pchName = GEconManager()->GetItemSchema()->GetItemDefinition( defIndex )->GetDefinitionName();

		CFmtStr strQuality;
		const char *pchQuality = "";
		switch ( quality )
		{
		case AE_VINTAGE:	pchQuality = "(VINTAGE)";	break;
		case AE_UNIQUE:		pchQuality = "";			break;
		case AE_COMMUNITY:	pchQuality = "(COMMUNITY)";	break;
		case AE_RARITY3:	pchQuality = "(WELL DESIGNED)";	break;
		case AE_RARITY4:	pchQuality = "(UNUSUAL)";	break;
		case AE_SELFMADE:	pchQuality = "(SELFMADE)";	break;
		default:
			strQuality.sprintf( "(%d)", quality );
			pchQuality = strQuality;
			break;
		}

		desc.Format( "%s %s", pchName, pchQuality );
	}

	bool YldLoadTradesFromSQL( CUtlVector<UserTrade_t> &vecUserTrades, uint32 nTimestampStart, uint32 nTimestampEnd )
	{
		Msg( "Querying ItemAudit for trade info...\n" );
		uint32 nStart = nTimestampStart;
		uint32 nEnd = nTimestampStart;
		int nRecords = 0;
		while ( nStart < nTimestampEnd )
		{
			nStart = nEnd;
			nEnd += (1*60*60); // one hours at a time
			nEnd = min( nEnd, nTimestampEnd );

			CSQLAccess sqlAccess;
			uint32 cRows = 0;
			sqlAccess.AddBindParam( nStart );
			sqlAccess.AddBindParam( nEnd );
			bool bRes = sqlAccess.BYieldingExecute( "calc_item_worth", 
				"select top(300000) OwnerID,Action,Data,Timestamp,Item.DefIndex,Item.EQuality from ItemAudit "
				"join Item on Item.ID=ItemAudit.ItemID "
				"where (Action=24 or Action=34) and Timestamp >= ? and Timestamp < ? "
				"and OwnerID > Data "	// trades are stored in the DB with view from both sides - we can look at only one side by comparing steamID's
				"order by Timestamp,OwnerID", &cRows );

			if ( !bRes )
			{
				Msg( "SQL query fail with error %d\n", sqlAccess.GetResults()->GetError() );
				return false;
			}

			// we're out of rows
			if ( cRows == 0 )
				break;

			// build up each trade
			CTrade tradeCurrent;

			// add in all the trades
			FOR_EACH_SQL_RESULT( sqlAccess, 0, sqlRecord )
			{
				uint32 ownerID;
				int action;
				uint32 tradeTargetID;
				uint32 timestamp;
				int defIndex;
				int eQuality;

				bool bSuccess = sqlRecord.BGetUint32Value( 0, &ownerID );
				bSuccess &= sqlRecord.BGetIntValue( 1, &action );
				bSuccess &= sqlRecord.BGetUint32Value( 2, &tradeTargetID );
				bSuccess &= sqlRecord.BGetUint32Value( 3, &timestamp );
				bSuccess &= sqlRecord.BGetIntValue( 4, &defIndex );
				bSuccess &= sqlRecord.BGetIntValue( 5, &eQuality );

				if ( !bSuccess )
					break;

				nRecords++;

				UserTrade_t userTrade = { ownerID, tradeTargetID, defIndex, eQuality, action };
				vecUserTrades.AddToTail( userTrade );
			}

			Msg( "  %d records loaded\n", nRecords );
		}
		return true;
	}

	bool ParseAndFilterTrades( CUtlVector<UserTrade_t> &vecUserTrades, CTradeMatrix &matrixTrades, SolverParams_t &solver )
	{
		Msg( "converting loaded trades to trade matrix\n" );
		vecUserTrades.Sort( &UserTrade_t::SortFunc );

		// calculate number of trades each user has done - we may use that to filter
		CUtlMap<uint32, int, int> mapUserToTradeCount;
		mapUserToTradeCount.SetLessFunc( DefLessFunc(uint32) );
		uint32 nUser1Prev = 0;
		uint32 nUser2Prev = 0;
		FOR_EACH_VEC( vecUserTrades, i )
		{
			// count only distinct trades between two users
			if ( nUser1Prev != vecUserTrades[i].m_nUser1 && nUser2Prev != vecUserTrades[i].m_nUser2 )
			{
				int iMap = mapUserToTradeCount.Find( vecUserTrades[i].m_nUser1 );
				if ( iMap == mapUserToTradeCount.InvalidIndex() )
					iMap = mapUserToTradeCount.Insert( vecUserTrades[i].m_nUser1, 0 );
				mapUserToTradeCount[iMap] += 1;
				iMap = mapUserToTradeCount.Find( vecUserTrades[i].m_nUser2 );
				if ( iMap == mapUserToTradeCount.InvalidIndex() )
					iMap = mapUserToTradeCount.Insert( vecUserTrades[i].m_nUser2, 0 );
				mapUserToTradeCount[iMap] += 1;

				nUser1Prev = vecUserTrades[i].m_nUser1;
				nUser2Prev = vecUserTrades[i].m_nUser2;
			}
		}

		CTrade tradeCurrent;
		FOR_EACH_VEC( vecUserTrades, i )
		{
			if ( vecUserTrades[i].m_nUser1 == tradeCurrent.m_nOwnerID 
				&& vecUserTrades[i].m_nUser2 == tradeCurrent.m_nTargetID )
			{
				// same trade
			}
			else
			{
				// did anything really happen in the last trade?
				if ( tradeCurrent.IsCompleteTrade() )
				{
					// check our filter
					bool bPassFilter = true;
					if ( solver.m_bFilterTrades )
					{
						// walk through each trade entry, and make sure it's in the allowed map
						FOR_EACH_VEC( tradeCurrent.m_vecEntries, iEntry )
						{
							if ( !solver.m_vecDefIndexsAllowedInTrade.HasElement(tradeCurrent.m_vecEntries[iEntry].defIndex) )
							{
								bPassFilter = false;
								break;
							}
						}
					}
					if ( solver.m_bFilterTradesLoose )
					{
						// walk through each trade entry, and make we have at least one item in the map
						bPassFilter = false;
						FOR_EACH_VEC( tradeCurrent.m_vecEntries, iEntry )
						{
							if ( solver.m_vecDefIndexsAllowedInTrade.HasElement(tradeCurrent.m_vecEntries[iEntry].defIndex) )
							{
								bPassFilter = true;
								break;
							}
						}
					}
					if ( solver.m_nMinTrades )
					{
						// make sure both users meet the min trade requirement
						int iMap = mapUserToTradeCount.Find( tradeCurrent.m_nOwnerID );
						if ( !mapUserToTradeCount.IsValidIndex(iMap) || mapUserToTradeCount[iMap] < solver.m_nMinTrades )
							bPassFilter = false;
						iMap = mapUserToTradeCount.Find( tradeCurrent.m_nTargetID );
						if ( !mapUserToTradeCount.IsValidIndex(iMap) || mapUserToTradeCount[iMap] < solver.m_nMinTrades )
							bPassFilter = false;
					}
					if ( solver.m_bRequireValue )
					{
						if ( tradeCurrent.m_flValue == 0.0f )
							bPassFilter = false;
					}

					if ( bPassFilter )
					{
						tradeCurrent.MakePositive();
						matrixTrades.AddTrade( tradeCurrent );

						Msg( "added trade of value %.2f:\n", tradeCurrent.m_flValue );
						FOR_EACH_VEC( tradeCurrent.m_vecEntries, i )
						{
							CUtlString desc;
							BuildItemDescription( tradeCurrent.m_vecEntries[i].defIndex, tradeCurrent.m_vecEntries[i].eQuality, desc );
							Msg( "   %d %s\n", (int)tradeCurrent.m_vecEntries[i].flValue, desc.Get() );

						}
					}
				}

				// reset the current trade
				tradeCurrent.Init( 0, vecUserTrades[i].m_nUser1, vecUserTrades[i].m_nUser2 );
			}

			// add in the trade to the current set
			int iMap = solver.m_mapDefIndexToValue.Find( vecUserTrades[i].m_nDefIndex );
			if ( iMap != solver.m_mapDefIndexToValue.InvalidIndex() )
			{
				float flValue = solver.m_mapDefIndexToValue[iMap];
				tradeCurrent.AddValue( vecUserTrades[i].m_nAction == k_EItemActionItemTraded_Add ? flValue : 0-flValue );
			}
			else
			{
				tradeCurrent.AddEntry( vecUserTrades[i].m_nDefIndex, vecUserTrades[i].m_eQuality, vecUserTrades[i].m_nAction == k_EItemActionItemTraded_Add ? 1.0f : -1.0f );
			}
		}

		return true;
	}

	bool CalculateItemValue( CUtlVector<UserTrade_t> &vecUserTrades, SolverParams_t &solver )
	{
		CTradeMatrix matrixTrades;
		ParseAndFilterTrades( vecUserTrades, matrixTrades, solver );

		// convert the trade matrix to a sparse matrix, which is optimized for doing least squares
		Msg( "Converting data into sparse matrix...\n" );
		CSparseMatrix matEquations;
		CUtlVector<int> vecTradeVolume;
		matrixTrades.MakeSparseMatrix( matEquations, vecTradeVolume );

		if ( matEquations.Width() < 1 || matEquations.Height() < 1 )
		{
			Msg( "no trades to analyze\n" );
			return false;
		}

		const CUtlMap<int, float, int> &mapTradeIndexToValue = matrixTrades.GetMapTradeIndexToValue();
		if ( mapTradeIndexToValue.Count() == 0 )
		{
			Msg( "no trades in batch contain a crate key\n" );
			return false;
		}

		// convert our map of trade values into the trade value matrix, now that we know how big it's going to be
		CVariableMatrix matrixTradeValueB( matEquations.Height(), 1 );
		for ( int i = 0; i < min(matEquations.Height()-1,128); i++ )
			matrixTradeValueB.SetElement( i, 0, 0.0f );

		FOR_EACH_MAP_FAST( mapTradeIndexToValue, iMap )
		{
			matrixTradeValueB.SetElement( mapTradeIndexToValue.Key(iMap), 0, mapTradeIndexToValue[iMap] );
		}

		// this is the matrix we're solving into
		CVariableMatrix matrixItemValueX( matEquations.Width(), 1 );
		for ( int i = 0; i < min(matEquations.Width()-1,128); i++ )
			matrixItemValueX.SetElement( i, 0, 0.0f );

		Msg( "calculating least squares fit for %d items in %d trades, with %d valued trades\n", matEquations.Width(), matEquations.Height(), mapTradeIndexToValue.Count() );
		MatrixMath::LeastSquaresFit( matEquations, matrixTradeValueB, matrixItemValueX );

		// sanity check
/*
		int iColumnHeavyHair = 128;
		for ( int i = 0; i < matEquations.Height(); i++ )
		{
			if ( matEquations.Element( i, iColumnHeavyHair ) != 0.0f )
			{
				Msg( "Heavy hair in %d, %d with quantity %.2f, value $%.2f, solution $%.2f\n", 
					i, iColumnHeavyHair, 
					matEquations.Element(i, iColumnHeavyHair), 
					matrixTradeValueB.Element(i, 0), 
					matrixItemValueX.Element(iColumnHeavyHair, 0) );
			}
		}
*/

		// build a final list, so we can sort it
		CUtlVector<item_t> vecItems( 0, matrixItemValueX.Height() );
		for ( int i = 0; i < matrixItemValueX.Height(); i++ )
		{
			// look up in the trade matrix
			item_t item;
			matrixTrades.GetItemFromColumn( i, &item.defIndex, &item.quality );
			item.nVolume = vecTradeVolume[i] /* / 2 */;
			item.flValue = matrixItemValueX.Element( i, 0 );
			vecItems.AddToTail( item );
		}

		vecItems.Sort( &CJobCalcItemValue::SortItemsByValue );

		// printing out item values
		Msg( "  volume  value  item\n" );
		for ( int i = 0; i < vecItems.Count(); i++ )
		{
			item_t &item = vecItems[i];
			if ( vecItems[i].nVolume < 1 )
				continue;

			CUtlString sName;
			BuildItemDescription( item.defIndex, item.quality, sName );
			Msg( "  %6d  $%4.2f  %s (%d)\n", item.nVolume, max( 0.0f, item.flValue ), sName.Get(), item.defIndex );

			TradeItemAndQuality_t ti = { vecItems[i].defIndex, vecItems[i].quality };
			solver.m_mapItemTypeToValue.Insert( ti, vecItems[i].flValue );
		}

		return true; 
	}

	struct item_t { float flValue; int nVolume; int defIndex; int quality; };
	static int SortItemsByValue( const item_t *lhs, const item_t *rhs )
	{
		if ( lhs->flValue < rhs->flValue )
			return 1;
		else if ( lhs->flValue > rhs->flValue )
			return -1;
		return 0;
	}

};


//-----------------------------------------------------------------------------
// Purpose: calculates the worth of a set of items
//-----------------------------------------------------------------------------
GC_CON_COMMAND( calc_item_worth, "calc item worth" )
{
	if ( GGCHost()->GetUniverse() == k_EUniversePublic )
	{
		Msg( "no no no\n");
		return;
	}

	CGCJob *pJob = new CJobCalcItemValue( GGCEcon() );
	pJob->StartJob( NULL );
}

