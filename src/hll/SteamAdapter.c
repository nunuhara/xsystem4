/* Copyright (C) 2026 kichikuou <KichikuouChrome@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://gnu.org/licenses/>.
 */

#include "hll.h"

HLL_WARN_UNIMPLEMENTED(false, bool, SteamAdapter, Init, void);
//void SteamAdapter_Dispose(void);
//void SteamAdapter_Update(void);
HLL_WARN_UNIMPLEMENTED(0, int, SteamAdapter, GetAppID, void);
//void SteamAdapter_UpdateCallbacks(void);
//bool SteamAdapter_PullNextCallback(void);
//int SteamAdapter_GetCallbackType(void);
//void SteamAdapter_FreeLastCallback(void);
//void SteamAdapter_ResetAllStats(void);
//bool SteamAdapter_StoreStats(void);
//bool SteamAdapter_UnlockAchievement(struct string *achName);
//bool SteamAdapter_SetStatInt(struct string *achName, int value);
//bool SteamAdapter_SetStatFloat(struct string *achName, float value);
//bool SteamAdapter_IndicateAchievementProgress(struct string *achName, int currProgress, int maxProgress);
//int SteamAdapter_GetNumAchievements(void);
//bool SteamAdapter_GetAchievementNameByIndex(int index, struct string **achName);
//bool SteamAdapter_IsOverlayEnabled(void);
//void SteamAdapter_SetOverlayNotificationPosition(int position);
//int SteamAdapter_GetCallback_UserStatsReceived(struct page **out);
//int SteamAdapter_GetCallback_UserStatsStored(struct page **out);
//int SteamAdapter_GetCallback_UserAchievementStored(struct page **out);

HLL_LIBRARY(SteamAdapter,
	    HLL_EXPORT(Init, SteamAdapter_Init),
	    HLL_TODO_EXPORT(Dispose, SteamAdapter_Dispose),
	    HLL_TODO_EXPORT(Update, SteamAdapter_Update),
	    HLL_EXPORT(GetAppID, SteamAdapter_GetAppID),
	    HLL_TODO_EXPORT(UpdateCallbacks, SteamAdapter_UpdateCallbacks),
	    HLL_TODO_EXPORT(PullNextCallback, SteamAdapter_PullNextCallback),
	    HLL_TODO_EXPORT(GetCallbackType, SteamAdapter_GetCallbackType),
	    HLL_TODO_EXPORT(FreeLastCallback, SteamAdapter_FreeLastCallback),
	    HLL_TODO_EXPORT(ResetAllStats, SteamAdapter_ResetAllStats),
	    HLL_TODO_EXPORT(StoreStats, SteamAdapter_StoreStats),
	    HLL_TODO_EXPORT(UnlockAchievement, SteamAdapter_UnlockAchievement),
	    HLL_TODO_EXPORT(SetStatInt, SteamAdapter_SetStatInt),
	    HLL_TODO_EXPORT(SetStatFloat, SteamAdapter_SetStatFloat),
	    HLL_TODO_EXPORT(IndicateAchievementProgress, SteamAdapter_IndicateAchievementProgress),
	    HLL_TODO_EXPORT(GetNumAchievements, SteamAdapter_GetNumAchievements),
	    HLL_TODO_EXPORT(GetAchievementNameByIndex, SteamAdapter_GetAchievementNameByIndex),
	    HLL_TODO_EXPORT(IsOverlayEnabled, SteamAdapter_IsOverlayEnabled),
	    HLL_TODO_EXPORT(SetOverlayNotificationPosition, SteamAdapter_SetOverlayNotificationPosition),
	    HLL_TODO_EXPORT(GetCallback_UserStatsReceived, SteamAdapter_GetCallback_UserStatsReceived),
	    HLL_TODO_EXPORT(GetCallback_UserStatsStored, SteamAdapter_GetCallback_UserStatsStored),
	    HLL_TODO_EXPORT(GetCallback_UserAchievementStored, SteamAdapter_GetCallback_UserAchievementStored)
	    );
