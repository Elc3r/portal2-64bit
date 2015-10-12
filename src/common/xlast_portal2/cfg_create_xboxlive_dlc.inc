$<<<
//		This is required syntax for the dummy DLC xlast:
//		$OFFERID 0000003
//		$LICENSEMASK 03000001
//		$HASCOST false
//		$DASHDISPLAY Portal2_DLC04
//		$INCLUDE ../cfg_create_xboxlive_dlc.inc
$>>>
<?xml version="1.0" encoding="UTF-16" standalone="no"?>
<XboxLiveSubmissionProject Version="2.0.20353.0">
	<ContentProject clsid="{AED6156D-A870-4FF7-924F-F375495A222A}" Name="dlc" TitleID="45410912" TitleName="Portal 2" ActivationDate="01/05/2011" PubOfferingID="$OFFERID" PubBitFlags="FFFFFFFF" HasCost="$HASCOST" IsMarketplace="true" AllowProfileTransfer="true" AllowDeviceTransfer="true" DashIconPath="..\images\null.png " TitleIconPath="..\images\null.png" ContentType="0x00000002">
		<LanguageSettings clsid="{F5BA1EE2-D217-447C-93C7-3C7AA6F25DD5}">
			<Language clsid="{6424EAA3-FA00-4B6C-8CFB-BF063FC18845}" DashDisplayName="$LOCALIZEDSTRING(lang=en-US) $DASHDISPLAY_NAME" Description="$LOCALIZEDSTRING(lang=en-US) $DASHDISPLAY_DESC"/>
			<Language clsid="{6424EAA4-FA00-4B6C-8CFB-BF063FC18845}" DashDisplayName="$LOCALIZEDSTRING(lang=ja-JP) $DASHDISPLAY_NAME" Description="$LOCALIZEDSTRING(lang=ja-JP) $DASHDISPLAY_DESC"/>
			<Language clsid="{6424EAA5-FA00-4B6C-8CFB-BF063FC18845}" DashDisplayName="$LOCALIZEDSTRING(lang=de-DE) $DASHDISPLAY_NAME" Description="$LOCALIZEDSTRING(lang=de-DE) $DASHDISPLAY_DESC"/>
			<Language clsid="{6424EAA6-FA00-4B6C-8CFB-BF063FC18845}" DashDisplayName="$LOCALIZEDSTRING(lang=fr-FR) $DASHDISPLAY_NAME" Description="$LOCALIZEDSTRING(lang=fr-FR) $DASHDISPLAY_DESC"/>
			<Language clsid="{6424EAA7-FA00-4B6C-8CFB-BF063FC18845}" DashDisplayName="$LOCALIZEDSTRING(lang=es-ES) $DASHDISPLAY_NAME" Description="$LOCALIZEDSTRING(lang=es-ES) $DASHDISPLAY_DESC"/>
			<Language clsid="{6424EAA8-FA00-4B6C-8CFB-BF063FC18845}" DashDisplayName="$LOCALIZEDSTRING(lang=it-IT) $DASHDISPLAY_NAME" Description="$LOCALIZEDSTRING(lang=it-IT) $DASHDISPLAY_DESC"/>
			<Language clsid="{6424EAAE-FA00-4B6C-8CFB-BF063FC18845}" DashDisplayName="$LOCALIZEDSTRING(lang=ru-RU) $DASHDISPLAY_NAME" Description="$LOCALIZEDSTRING(lang=ru-RU) $DASHDISPLAY_DESC"/>
		</LanguageSettings>
		<Contents clsid="{0D8B38B9-F5A8-4050-8F8D-81F67E3B2456}">
			<File clsid="{8A0BC3DD-B402-4080-8E34-C22144FC1ECE}" SourceName="..\images\null.png" TargetName="null.png"/>
		</Contents>
		<ContentOffers clsid="{146485F0-DCD7-4AB1-97E1-9B0E64150499}">
			<ContentOffer clsid="{4AF8FE5B-CCF2-4C23-852F-D91A94AE0E24}" friendlyName="DLC" title="$LOCALIZEDSTRING(lang=en-US) $DASHDISPLAY_TITLE" sellText="$LOCALIZEDSTRING(lang=en-US) $DASHDISPLAY_SELL" licenseMask="0x$LICENSEMASK" contentCategory="0x00000001" visibility="2" previewOfferId="0x00000000" offerId="0x00000000" banner="banner.png" licenseLevel="2" consumable="false"/>
		</ContentOffers>
	</ContentProject>
</XboxLiveSubmissionProject>
