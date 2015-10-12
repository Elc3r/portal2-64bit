-- 
-- Creates an item and item audit record with a new valid ID. If the item is a golden wrench
-- it adds the new item to that table too.
-- 
IF OBJECT_ID( 'dbo.sp_create_440_item') IS NOT NULL
	DROP PROCEDURE dbo.sp_create_440_item;
GO
create PROCEDURE dbo.sp_create_440_item
	@AccountId INT,
	@DefIndex INT
AS
	declare @NextId BIGINT;
	select @NextId=MAX(id)+1 from App440.Item;
	INSERT INTO App440.Item (ID, AccountID, DefIndex, Level, EQuality, Inventory, Quantity )
		VALUES( @NextId, @AccountId, @DefIndex, 1, 1, 0, 1 );
	INSERT INTO App440.ItemAudit (ItemID, TimeStamp, Action, OwnerID, ServerIP, ServerPort, Data )
		VALUES( @NextId, DATEDIFF( s, '1970', GETDATE() ), 3, @AccountId, 0, 0, 0);
	IF( @DefIndex = 169 )
		INSERT INTO App440.GoldenWrench (ItemID, TimeStamp, AccountID ) 
			VALUES( @NextId, DATEDIFF( s, '1970', GETDATE() ), @AccountId );
GO


exec dbo.sp_create_440_item @AccountId = 178009, @DefIndex = 171
