#!/usr/bin/env python3
"""
Builds Yorune_26_71.dll for Minecraft Bedrock 1.26.7101.0 (26.71) from original_client.dll.

Only the current numbers are written here. original_client.dll is checked by its checksum, so what a place held
before is read from that file when it is needed.

The menu blob comes from build_menu.sh (clickgui_sidebar_26_71.c + clickgui_art_26_71.h).

Reads:
  - original_client.dll (never modified)
  - yorune_26_71_re_dump.json (where the client looks up addresses, and the current ones)
  - hitbox_bow_ext_26_71.bin (compiled .hbext section, from build_hbext.sh)

Writes:
  - Yorune_26_71.dll (patched build for MC 1.26.7101.0)
  - yorune_26_71_patch_manifest.json (complete record of every applied patch)
"""

import hashlib
import json
import os
import struct
import sys
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_REG_RIP

WORKSPACE = os.path.dirname(os.path.abspath(__file__))
OLD_NAME = bytes.fromhex("426f72696f6e")   # what the original calls itself; replaced everywhere below
SRC_DLL = os.path.join(WORKSPACE, "original_client.dll")
OUT_DLL = os.path.join(WORKSPACE, "Yorune_26_71.dll")
DUMP_JSON = os.path.join(WORKSPACE, "yorune_26_71_re_dump.json")
MANIFEST_JSON = os.path.join(WORKSPACE, "yorune_26_71_patch_manifest.json")

ORIGINAL_SHA256 = "4f61137445f8b50dc3dae876abfa7c18ea06a5560dd84807d7c1680fcaa1f0c2"
ORIGINAL = b""          # the file above, once main() has checked it

B_BASE = 0x180000000
IAT_GETMODULEHANDLEW_VA = 0x180339FD8

# Verified & disambiguated MC 1.26.7101.0 (26.71) RVAs (on top of exact_unique / relaxed_unique in dump)
EXTRA_RESOLVED_SIGS = {
    4:   (0x01BDCDC0, "Actor::getAttachPos(Vec3&, ActorLocation, float) (reads mAABB @ +0x250)"),
    7:   (0x01BF1950, "Actor::save(CompoundTag&) (sub rsp, 0x4f8; mov [rbp+0x440], rdx; fixes .nbt entity serialization)"),
    8:   (0x01C62949, "RenderMaterialGroup::common LEA site"),
    9:   (0x05E1A0EC, "E8 call site inside MeshHelpers::renderMeshImmediately -> Mesh::renderMesh 0x4b746c0 (BlockESP draw)"),
    14:  (0x00B2EC56, "ItemStack::vtable LEA site inside InventoryAction::ctor"),
    20:  (0x0450F380, "NetworkItemStackDescriptor::NetworkItemStackDescriptor(ItemStack const&)"),
    23:  (0x06468B97, "Hook [0] UIScene::render -> E8 ScreenView::setupAndRender (target 0x644c420)"),
    24:  (0x00E8965C, "Hook [1] InGamePlayScreen::_renderLevel -> E8 LevelRenderer::renderLevel (target 0x5d0d930; drives onLevelRender)"),
    25:  (0x0160EFF0, "Hook [2] ClientInstanceScreenModel::sendChatMessage (drives .commands)"),
    26:  (0x03F01DE0, "Hook [3] MultiPlayerLevel::tick (drives ModuleManager::onTick)"),
    28:  (0x01455529, "Hook [5] E8 call site (target 0x1698c80; ContainerScreenController)"),
    29:  (0x012E8FF0, "Hook [6] onMove hook (calls ClientInstance::getLocalPlayer vt+0x68)"),
    35:  (0x03D75290, "Hook [11] Dimension::getTimeOfDay (disambiguated exact_multi aligned function entry)"),
    37:  (0x00E3B7A0, "Hook [13] login data builder (sets DeviceOS, input modes, DeviceId...); same opening steps and same 26 arguments"),
    47:  (0x062562E0, "Hook [22] unique float chain anchor"),
    48:  (0x0325FAF0, "Hook [23] relaxed_unique function entry"),
    49:  (0x0518B070, "Hook [24] Actor::mRemoved hook (reads [Actor + 0x299])"),
    50:  (0x00B496C0, "Hook [25] relaxed_unique function entry (vt+0x6e0)"),
    51:  (0x01C331D0, "Hook [26] GuiData::displayClientMessage (drives ModuleManager::vt+0x98)"),
    53:  (0x0A543C60, "Hook [28] unique ucomiss [rcx+0x10] hook"),
    55:  (0x05D0CC91, "Hook [30] LevelRenderer cave-culling E8 call site (target MC+0x5d3a5c0; fixes underground caves in Freecam/Xray/NoClip)"),
    56:  (0x037885C0, "Hook [31] disambiguated exact_multi (cmp dl, 0xe)"),
    60:  (0x04FC99E0, "Hook [35] LiquidBlock::getCollisionShape (drives Jesus/Phase)"),
    62:  (0x035C9750, "Hooks [59..66] LocalPlayer::ctor vtable LEA (targets MC+0x10450f70)"),
    67:  (0x008E3C80, "Hook [38] Mouse input pump (xmm13..6 + Mouse::_instance globals)"),
    74:  (0x06563050, "Hook [44] unique pointer-chain leaf (+0x188)"),
    75:  (0x05FC4DA0, "Hook [45] BlockTessellator::tessellateInWorld (Xray core hook)"),
    76:  (0x0603A160, "Hook [46] BlockTessellator secondary tessellation hook"),
    77:  (0x05FB3EB0, "Hook [47] BlockTessellator::tessellateBlockInWorld (fixes Xray invisible ores)"),
    78:  (0x02FFFDD0, "Hook [48] RenderChunkGeometry::updateVisibility (inner callee 0x77e6cc0)"),
    79:  (0x033AD750, "Hook [49] Player::attack(result*, target, ...): tells modules about each hit (Switcher, the PvP modules)"),
    80:  (0x0F29F8A0, "Hook [50] Fly/movement physics system"),
    83:  (0x04992AB0, "Hook [53] unique float/gamma override hook"),
    85:  (0x0633D890, "Hook [55] login data signer: key type check with mask 0x6f, data in rdx (EditionFaker: DeviceOS)"),
    86:  (0x01210E20, "Hook [56] MinecraftGame::onTick"),
    93:  (0x013EDD8C, "button.destroy_or_attack press handler: its vtable LEA in the button registration (AutoMine start)"),
    94:  (0x01438C33, "button.destroy_or_attack release handler: vtable LEA in its copy stub (AutoMine stop)"),
    96:  (0x016725E0, "Non-hook 4-arg (rcx, edx, r8d, r9d) overload"),
    101: (0x01675F04, "ContainerScreenController::_getItemStack E8 call site (target 0x1675820; fixes ChestStealer)"),
    103: (0x010C15BF, "Non-hook 0x1c-byte 4x movss [r12+0x30..0x3c] patch site"),
    119: (0x00F4B0C1, "Mouse::_instance RIP-rel site in Mouse::next() (fixes ClickGUI scroll & mouse hook)"),
    122: (0x07CE2582, "Freecam Mode 0 camera position write (0x1e bytes: movss [rbx/rdi + 0x48/4c/50])"),
    123: (0x04F55430, "LocateCommand biome destination height helper (fixes .locate <biome>)"),
    124: (0x04F55A30, "Disambiguated exact_multi (adjacent to BiomeSourceUtil::locateBiome 0x4f54a00)"),
    126: (0x0A762D61, "LocateCommand biome predicate functor vtable LEA site (targets MC+0x106af520; fixes .locate <biome>)"),
}

# Numbers in the client's code that are different on 26.71:
# (insn_va, current number, label)
CURRENT_NUMBERS = [
    # MinecraftGame startup & members
    (0x180037E90, 0x09F8, "MinecraftGame::mClientInstances"),
    (0x180037EA3, 0x0328, "MinecraftGame::vtable isLoading slot"),
    (0x18009CDEC, 0x0200, "MinecraftGame::canUseKeys"),
    (0x1800AFA84, 0x0200, "MinecraftGame::canUseKeys"),
    (0x1800FE88D, 0x0200, "MinecraftGame::canUseKeys"),
    (0x180057C27, 0x06C8, "MinecraftGame::mTextures"),
    (0x180058A8D, 0x06C8, "MinecraftGame::mTextures"),
    (0x1801F64BC, 0x06D0, "MinecraftGame::mTextures ctrl block"),
    (0x180037EE9, 0x0760, "MinecraftGame::mFontRepository"),
    # ClientInstance::mMatrixStack companion fields
    (0x1800AA84B, 0x0400, "ClientInstance::mMatrixStack dirty flag"),
    (0x1800AA852, 0x03E8, "ClientInstance::mMatrixStack deque size"),
    (0x1800AA859, 0x03E0, "ClientInstance::mMatrixStack deque off"),
    (0x1800AA865, 0x03D0, "ClientInstance::mMatrixStack deque map"),
    (0x1800AA86C, 0x03D8, "ClientInstance::mMatrixStack deque mapsize"),
    (0x1801F676A, 0x0400, "ClientInstance::mMatrixStack dirty flag"),
    (0x1801F6771, 0x03E8, "ClientInstance::mMatrixStack deque size"),
    (0x1801F6778, 0x03E0, "ClientInstance::mMatrixStack deque off"),
    (0x1801F6784, 0x03D0, "ClientInstance::mMatrixStack deque map"),
    (0x1801F678B, 0x03D8, "ClientInstance::mMatrixStack deque mapsize"),
    (0x1800ABCB5, 0x03E0, "ClientInstance::mMatrixStack deque off"),
    (0x1800ABCC2, 0x03D0, "ClientInstance::mMatrixStack deque map"),
    (0x1800ABCC9, 0x03D8, "ClientInstance::mMatrixStack deque mapsize"),
    (0x1800AC020, 0x03E0, "ClientInstance::mMatrixStack deque off"),
    (0x1800AC02D, 0x03D0, "ClientInstance::mMatrixStack deque map"),
    (0x1800AC034, 0x03D8, "ClientInstance::mMatrixStack deque mapsize"),
    # ClientInstance float 2 & mCursorPos & DrawUtils::setCtx matrix & ScreenContext::mTessellator
    (0x18019CA4F, 0x04A8, "ClientInstance projection/FOV float 2"),
    (0x180142B79, 0x05B0, "ClientInstance::mCursorPos (CI vt+0x780/0x788)"),
    (0x1801ECF2D, 0x05B0, "ClientInstance::mCursorPos (ClickGUI::renderWindow)"),
    (0x18000B530, 0x0448, "DrawUtils::setCtx ClientInstance 4x4 matrix"),
    (0x18000B517, 0x00B0, "ScreenContext::mTessellator"),
    # Minecraft::mSimTimer & mRealTimer
    (0x18000B49A, 0x00F8, "Minecraft::mSimTimer"),
    (0x18000BC5A, 0x00F8, "Minecraft::mSimTimer"),
    (0x180079A18, 0x00F8, "Minecraft::mSimTimer"),
    (0x180163318, 0x00F8, "Minecraft::mSimTimer"),
    (0x18018CFB3, 0x00F8, "Minecraft::mSimTimer"),
    (0x18018CFBE, 0x0100, "Minecraft::mRealTimer (Timer::onTick)"),
    (0x18018CFDE, 0x00F8, "Minecraft::mSimTimer"),
    (0x18018CFEB, 0x0100, "Minecraft::mRealTimer"),
    # LevelRenderer::mLevelRendererPlayer (see CI vt+0x510)
    (0x18000B5D6, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x18000BB5F, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x18010B342, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x18010C037, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x1801226C1, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x180127520, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x18012E881, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x18012EDB8, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x180139F8B, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x1801C0DF9, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    (0x1801DF19F, 0x0488, "LevelRenderer::mLevelRendererPlayer"),
    # Actor / Player members:
    (0x18007A120, 0x0150, "Actor::mEntityData (Actor::getNameTag)"),
    (0x18009FD1D, 0x0150, "Actor::mEntityData (getInt64 owner)"),
    (0x180149F3C, 0x0150, "Actor::mEntityData (hasData 0x81)"),
    (0x18023AB6E, 0x0150, "Actor::mEntityData (getPos 0x1c)"),
    (0x18023ABD9, 0x0150, "Actor::mEntityData (hasData 0x81)"),
    (0x1800570E0, 0x0200, "Actor::mLevel (centralized getter)"),
    (0x18007A5E6, 0x0200, "Actor::mLevel (inlined)"),
    (0x18007A6A6, 0x0200, "Actor::mLevel (inlined)"),
    (0x18007A766, 0x0200, "Actor::mLevel (inlined)"),
    (0x1800540F4, 0x0200, "Actor::mLevel (inlined player list)"),
    (0x18007A7A0, 0x0248, "Actor::mStateVectorComponent (centralized getter, LP vt+0x060/0x0b0)"),
    (0x180105646, 0x0248, "Actor::mStateVectorComponent (inlined)"),
    (0x18007A7B0, 0x0250, "Actor::mAABBShapeComponent (centralized getter, LP vt+0x2a0 & getAttachPos)"),
    (0x18007A7C0, 0x0258, "Actor::mActorRotationComponent (centralized getter, LP vt+0x388/0x5e0)"),
    (0x18007A7F5, 0x05E0, "Player +0x5e0 (Player::ctor 0x336cd3d)"),
    (0x18007A7D0, 0x05F8, "Player::mSupplies (centralized getter, LP vt+0x268/0x390)"),
    (0x18007A7E0, 0x0AB0, "Player::mTransactionManager (centralized getter, Player::ctor 0x336d21b)"),
    (0x18007A9E0, 0x0AE0, "Player::mGameMode (centralized getter, LP vt+0x5e8)"),
    (0x18007A80B, 0x0AF8, "Player +0xaf8 (Player::ctor 0x336d97c)"),
    # NOTE: Level::mPlayerList (+0x4e0), mHitResult (+0x1e8), mItemRegistry (+0x198/+0x1a0) and mDimensionManager (+0x318)
    # are already right in the original client (see Level vt+0x50, vt+0x9f8, vt+0xa78, vt+0xc40) -> NO patch needed!
    # GameData::setTimerSpeed (0x18009ce60) unpatched ClientInstance::mMinecraft & Minecraft timers:
    (0x18009CE64, 0x01E0, "ClientInstance::mMinecraft (setTimerSpeed)"),
    (0x18009CE6B, 0x00F8, "Minecraft::mSimTimer (setTimerSpeed)"),
    (0x18009CE79, 0x0100, "Minecraft::mRealTimer (setTimerSpeed)"),
    # LevelData::mValues & mOverrides unordered_map:
    (0x18003C8B0, 0x0600, "LevelData::mOverrides mask (0x18003c870)"),
    (0x18003C8BA, 0x05D8, "LevelData::mOverrides head (0x18003c870)"),
    (0x18003C8C1, 0x05E8, "LevelData::mOverrides buckets (0x18003c870)"),
    (0x18003C8FB, 0x05C0, "LevelData::mValues mask (0x18003c870)"),
    (0x18003C905, 0x0598, "LevelData::mValues head (0x18003c870)"),
    (0x18003C90C, 0x05A8, "LevelData::mValues buckets (0x18003c870)"),
    (0x18003CC70, 0x0600, "LevelData::mOverrides mask (getGameType)"),
    (0x18003CC7A, 0x05D8, "LevelData::mOverrides head (getGameType)"),
    (0x18003CC81, 0x05E8, "LevelData::mOverrides buckets (getGameType)"),
    (0x18003CCBB, 0x05C0, "LevelData::mValues mask (getGameType)"),
    (0x18003CCC5, 0x0598, "LevelData::mValues head (getGameType)"),
    (0x18003CCCC, 0x05A8, "LevelData::mValues buckets (getGameType)"),
    # Actor::getDimension ([Actor + 0x1f0]):
    (0x180079A30, 0x01F0, "Actor::mDimension (centralized getter, 11 callers)"),
    # 5 ClientInstance::getLocalPlayer() sites that load the function first (vt+0x68):
    (0x1802548C1, 0x0068, "ClientInstance::getLocalPlayer hoisted mov vt+0x68"),
    (0x180254A4B, 0x0068, "ClientInstance::getLocalPlayer hoisted mov vt+0x68"),
    (0x180255529, 0x0068, "ClientInstance::getLocalPlayer hoisted mov vt+0x68"),
    (0x1802557E2, 0x0068, "ClientInstance::getLocalPlayer hoisted mov vt+0x68"),
    (0x18025582F, 0x0068, "ClientInstance::getLocalPlayer hoisted mov vt+0x68"),
    # ClientInstance::getOptions (CI vt+0x4a0):
    (0x180049390, 0x0EB0, "ClientInstance::mOptions (getOptions, CI vt+0x4a0)"),
    # GameRenderer::mProjectionMatrix (set in GameRenderer::ctor)
    # & MinecraftGame::mGameRenderer (MG vt+0x360):
    (0x1800403E0, 0x0440, "GameRenderer::mProjectionMatrix"),
    (0x18000B57A, 0x1680, "MinecraftGame::mGameRenderer (DrawUtils::setCtx)"),
    (0x180119F38, 0x1680, "MinecraftGame::mGameRenderer"),
    (0x1801204A9, 0x1680, "MinecraftGame::mGameRenderer"),
    (0x1801270E4, 0x1680, "MinecraftGame::mGameRenderer (StorageESP)"),
    (0x18013CC3A, 0x1680, "MinecraftGame::mGameRenderer"),
    # 4 non-global ClientInstance::mMinecraftGame, mLevelRenderer, LevelRenderer::mLevelRendererPlayer:
    (0x180119F31, 0x01D0, "ClientInstance::mMinecraftGame (non-global)"),
    (0x1801204A2, 0x01D0, "ClientInstance::mMinecraftGame (non-global)"),
    (0x1801270DD, 0x01D0, "ClientInstance::mMinecraftGame (StorageESP)"),
    (0x18013CC33, 0x01D0, "ClientInstance::mMinecraftGame (non-global)"),
    (0x180119F95, 0x01F0, "ClientInstance::mLevelRenderer (non-global)"),
    (0x1801204E8, 0x01F0, "ClientInstance::mLevelRenderer (non-global)"),
    (0x180127133, 0x01F0, "ClientInstance::mLevelRenderer (StorageESP)"),
    (0x18013CCA5, 0x01F0, "ClientInstance::mLevelRenderer (non-global)"),
    (0x180119F9C, 0x0488, "LevelRenderer::mLevelRendererPlayer (non-global)"),
    (0x1801204EF, 0x0488, "LevelRenderer::mLevelRendererPlayer (non-global)"),
    (0x18012713A, 0x0488, "LevelRenderer::mLevelRendererPlayer (non-global)"),
    (0x18013CCAC, 0x0488, "LevelRenderer::mLevelRendererPlayer (non-global)"),
    # LevelRendererPlayer::mOrigin (see LevelRenderer::renderLevel):
    (0x18000B5DD, 0x0654, "LevelRendererPlayer::mOrigin (DrawUtils::setCtx)"),
    (0x18000BB66, 0x0654, "LevelRendererPlayer::mOrigin (DrawUtils)"),
    (0x18010B349, 0x0654, "LevelRendererPlayer::mOrigin (Tracer)"),
    (0x18010C03E, 0x0654, "LevelRendererPlayer::mOrigin (Tracer)"),
    (0x180119FA3, 0x0654, "LevelRendererPlayer::mOrigin"),
    (0x1801204F6, 0x0654, "LevelRendererPlayer::mOrigin"),
    (0x1801226C8, 0x0654, "LevelRendererPlayer::mOrigin (NameTags)"),
    (0x180127141, 0x0654, "LevelRendererPlayer::mOrigin (StorageESP)"),
    (0x180127527, 0x0654, "LevelRendererPlayer::mOrigin (StorageESP)"),
    (0x18012E888, 0x0654, "LevelRendererPlayer::mOrigin (BlockESP)"),
    (0x18012EDBF, 0x0654, "LevelRendererPlayer::mOrigin (BlockESP)"),
    (0x180139F92, 0x0654, "LevelRendererPlayer::mOrigin (ItemESP)"),
    (0x18013CCB3, 0x0654, "LevelRendererPlayer::mOrigin"),
    (0x1801C0E00, 0x0654, "LevelRendererPlayer::mOrigin"),
    (0x1801DF1A6, 0x0654, "LevelRendererPlayer::mOrigin (Radar)"),
    # Actor::mRemoved (see Sig #49 & LP vt+0x170):
    (0x180001308, 0x0299, "Actor::mRemoved (Target::isValidTarget localPlayer)"),
    (0x180001322, 0x0299, "Actor::mRemoved (Target::isValidTarget localPlayer)"),
    (0x180001343, 0x0299, "Actor::mRemoved (Target::isValidTarget target)"),
    (0x180001918, 0x0299, "Actor::mRemoved (Target::isValidTarget helper)"),
    (0x180001DFC, 0x0299, "Actor::mRemoved (Target::isValidTarget helper)"),
    (0x1801225D9, 0x0299, "Actor::mRemoved (NameTags)"),
    (0x180137461, 0x0299, "Actor::mRemoved"),
    (0x180137482, 0x0299, "Actor::mRemoved"),
    (0x1801749AC, 0x0299, "Actor::mRemoved"),
    (0x1801749C2, 0x0299, "Actor::mRemoved"),
    (0x18019ED10, 0x0299, "Actor::mRemoved"),
    (0x18019ED3B, 0x0299, "Actor::mRemoved"),
    (0x1801CA65F, 0x0299, "Actor::mRemoved (Hitbox::onDisable restore)"),
    (0x180221EB0, 0x0299, "Actor::mRemoved"),
    (0x180221EDB, 0x0299, "Actor::mRemoved"),
    (0x18023D99A, 0x0299, "Actor::mRemoved"),
    (0x18023D9B4, 0x0299, "Actor::mRemoved"),
    (0x18023D9CD, 0x0299, "Actor::mRemoved"),
    # Built-in commands:
    # 1) MinecraftGame::mServerInstance (MG vt+0x490):
    (0x18016FE3A, 0x16B8, "MinecraftGame::mServerInstance (0x18016fe20)"),
    (0x18016FF67, 0x16B8, "MinecraftGame::mServerInstance (0x18016ff60)"),
    (0x18019D22C, 0x16B8, "MinecraftGame::mServerInstance (NBT module)"),
    (0x18019DE77, 0x16B8, "MinecraftGame::mServerInstance (NBT helper)"),
    (0x18022F710, 0x16B8, "MinecraftGame::mServerInstance (.setlore)"),
    (0x1802303F5, 0x16B8, "MinecraftGame::mServerInstance (.setoffhand)"),
    (0x18025475D, 0x16B8, "MinecraftGame::mServerInstance (.locate structure)"),
    (0x18025545F, 0x16B8, "MinecraftGame::mServerInstance (.locate biome)"),
    (0x180258779, 0x16B8, "MinecraftGame::mServerInstance (.nbt target)"),
    (0x180259A48, 0x16B8, "MinecraftGame::mServerInstance (.nbt write)"),
    (0x180260CA0, 0x16B8, "MinecraftGame::mServerInstance (.dupe)"),
    (0x180261610, 0x16B8, "MinecraftGame::mServerInstance (.enchant)"),
    (0x180263FE3, 0x16B8, "MinecraftGame::mServerInstance (.gamemode)"),
    (0x1802642CE, 0x16B8, "MinecraftGame::mServerInstance (.give)"),
    # 2) ServerInstance::mMinecraft:
    (0x18019D250, 0x00C0, "ServerInstance::mMinecraft (NBT module)"),
    (0x18025476D, 0x00C0, "ServerInstance::mMinecraft (.locate structure)"),
    (0x18025546F, 0x00C0, "ServerInstance::mMinecraft (.locate biome)"),
    (0x18025879B, 0x00C0, "ServerInstance::mMinecraft (.nbt target)"),
    # 3) Minecraft::mGameSession (see CI vt+0x040):
    (0x1800B1FF3, 0x00E0, "Minecraft::mGameSession (packet hook)"),
    (0x18019D257, 0x00E0, "Minecraft::mGameSession (NBT module)"),
    (0x180254774, 0x00E0, "Minecraft::mGameSession (.locate structure)"),
    (0x180255476, 0x00E0, "Minecraft::mGameSession (.locate biome)"),
    (0x1802587A2, 0x00E0, "Minecraft::mGameSession (.nbt target)"),
    # 4) WorldGenerator::getBiomeSource (see LocateCommand):
    (0x18002FF53, 0x0188, "WorldGenerator::getBiomeSource vt+0x188 (fixes .locate <biome>)"),
    # 5) LayeredAbilities Base layer (EnTT 0x68b75d48, stride 0x5b8):
    (0x180172382, 0x0174, "LayeredAbilities Base Flying type (Fly::onEnable)"),
    (0x18017238A, 0x0178, "LayeredAbilities Base Flying value (Fly::onEnable)"),
    (0x180172392, 0x01A4, "LayeredAbilities Base FlySpeed type (Fly::onEnable)"),
    (0x1801723A1, 0x01A8, "LayeredAbilities Base FlySpeed value (Fly::onEnable)"),
    (0x18017285D, 0x0180, "LayeredAbilities Base MayFly type (Fly::onTick)"),
    (0x180172865, 0x0184, "LayeredAbilities Base MayFly value (Fly::onTick)"),
    (0x180172872, 0x01A4, "LayeredAbilities Base FlySpeed type (Fly::onTick)"),
    (0x18017287A, 0x01A8, "LayeredAbilities Base FlySpeed value (Fly::onTick)"),
    (0x1801734CB, 0x01A4, "LayeredAbilities Base FlySpeed type (Fly::onDisable)"),
    (0x1801734D2, 0x01A8, "LayeredAbilities Base FlySpeed value (Fly::onDisable)"),
    (0x1801734F7, 0x0180, "LayeredAbilities Base MayFly type (Fly::onDisable)"),
    (0x1801734FE, 0x0184, "LayeredAbilities Base MayFly value (Fly::onDisable)"),
    (0x180173505, 0x0174, "LayeredAbilities Base Flying type (Fly::onDisable)"),
    (0x18017350C, 0x0178, "LayeredAbilities Base Flying value (Fly::onDisable)"),
    (0x180173518, 0x01A4, "LayeredAbilities Base FlySpeed type (Fly::onDisable)"),
    (0x18017351F, 0x01A8, "LayeredAbilities Base FlySpeed value (Fly::onDisable)"),
    # 6) Actor::mStateVectorComponent, inlined velocity/pos reads & writes:
    (0x1800799E0, 0x0248, "Actor::mStateVectorComponent (Actor::getHorizontalSpeed, Jesus packet hook)"),
    (0x18016A1B4, 0x0248, "Actor::mStateVectorComponent (inlined velocity write @ 0x18016a1b4)"),
    (0x18016B0B6, 0x0248, "Actor::mStateVectorComponent (NoClip::onMove velocity write, fixes 4600.dmp crash)"),
    (0x180172AE6, 0x0248, "Actor::mStateVectorComponent (inlined velocity write, Fly::onTick)"),
    (0x1801737F3, 0x0248, "Actor::mStateVectorComponent (inlined velocity write, Fly::onMove)"),
    (0x180173A86, 0x0248, "Actor::mStateVectorComponent (inlined velocity write, Fly::onMove)"),
    (0x180173C1B, 0x0248, "Actor::mStateVectorComponent (inlined velocity write, Fly::onMove)"),
    (0x180176A05, 0x0248, "Actor::mStateVectorComponent (inlined velocity write @ 0x180176a05)"),
    (0x18017E6EF, 0x0248, "Actor::mStateVectorComponent (inlined velocity write @ 0x18017e6ef)"),
    # 7) LocalPlayer::setSprinting(bool) (LP vt+0x470):
    (0x1800D0333, 0x0470, "LocalPlayer::setSprinting vt+0x470 (site 1)"),
    (0x1800D0353, 0x0470, "LocalPlayer::setSprinting vt+0x470 (site 2)"),
    (0x18017DD7B, 0x0470, "LocalPlayer::setSprinting vt+0x470 (Sprint::onTick)"),
    # 8) Level::getTime():
    (0x1801D7D15, 0x0410, "Level::getTime vt+0x410 (HUD time)"),
    # 9) ClientInstance camera right-vector (set in CI::ctor):
    (0x18019CB5A, 0x0488, "ClientInstance camera right.x (Freecam::onLevelRender strafe right)"),
    (0x18019CB70, 0x0490, "ClientInstance camera right.z (Freecam::onLevelRender strafe right)"),
    (0x18019CC46, 0x0488, "ClientInstance camera right.x (Freecam::onLevelRender strafe left)"),
    (0x18019CC65, 0x0490, "ClientInstance camera right.z (Freecam::onLevelRender strafe left)"),
    # Sites the first port missed, found by the outdated-offset check in deep_checks_26_71.py
    (0x18016332F, 0x0068, "ClientInstance::getLocalPlayer vtable slot (Twerk)"),
    (0x1801D6D68, 0x0068, "ClientInstance::getLocalPlayer vtable slot (HUD)"),
    (0x1801DF10D, 0x0678, "ClientInstance::mGuiData (Radar)"),
    (0x18026EB3E, 0x0678, "ClientInstance::mGuiData (command messages)"),
    (0x18026F552, 0x0678, "ClientInstance::mGuiData (command usage message)"),
    (0x1801F64CC, 0x06D0, "MinecraftGame::mTextures ctrl block"),
    (0x1801F64E1, 0x06C8, "MinecraftGame::mTextures"),
    # OffhandAllow: the two bit allow-offhand field moved (the game's "allow_off_hand" reader writes Item+0x220)
    (0x1800418A0, 0x0220, "Item::mAllowOffHand read (OffhandAllow)"),
    (0x1800418AB, 0x0220, "Item::mAllowOffHand write (OffhandAllow)"),
    # Actor / Player values the first port missed, found by audit_objects_26_71.py and checked in a running game.
    # Actor::mCategories (1 = player, 2 = mob). A wrong place rejects every target when AntiBot is on.
    (0x180001B9F, 0x0240, "Actor::mCategories (target filter, players only)"),
    (0x180001BBA, 0x0240, "Actor::mCategories (target filter, mobs only)"),
    (0x180001BE9, 0x0240, "Actor::mCategories (target filter, player check)"),
    (0x18009DDDA, 0x0240, "Actor::mCategories (HideAndSeekTool)"),
    # Actor::mHurtTime (+0x28; the game sets it to 10 at [LocalPlayer vt+0x488])
    (0x1801409B5, 0x01C4, "Actor::mHurtTime (ReachDisplay)"),
    (0x1801B5769, 0x01C4, "Actor::mHurtTime (hit counter)"),
    (0x1801B5859, 0x01C4, "Actor::mHurtTime (hit counter)"),
    (0x1801B5869, 0x01C4, "Actor::mHurtTime (hit counter)"),
    (0x1801B5885, 0x01C4, "Actor::mHurtTime (hit counter)"),
    (0x1801B592D, 0x01C4, "Actor::mHurtTime (hit counter)"),
    (0x1801B59EE, 0x01C4, "Actor::mHurtTime (hit counter)"),
    (0x1801C88D0, 0x01C4, "Actor::mHurtTime (Killaura hurt-time wait)"),
    (0x1801C89FC, 0x01C4, "Actor::mHurtTime (Killaura hurt-time wait)"),
    (0x1801C8B22, 0x01C4, "Actor::mHurtTime (Killaura hurt-time wait)"),
    # Actor tick count (+0x28; in a running game it goes up by 20 a second)
    (0x1801B416B, 0x01C0, "Actor::mTickCount (PearlTracker)"),
    # Player flag set while a block is being broken (+0x40, like the other Player values)
    (0x18004504F, 0x0B62, "Player destroying-block flag (Breaker)"),
    (0x180045058, 0x0B62, "Player destroying-block flag (Breaker)"),
    (0x18004505F, 0x0B62, "Player destroying-block flag (Breaker)"),
    # MinecraftGame's Xbox ID text. A wrong place gives a pointer, read as a text length: chat senders ran out of memory.
    (0x18022E398, 0x0288, "MinecraftGame::mXuid size (chat command)"),
    (0x18022E39F, 0x0290, "MinecraftGame::mXuid capacity (chat command)"),
    (0x18022E3A9, 0x0278, "MinecraftGame::mXuid (chat command)"),
    (0x18022E3DF, 0x0288, "MinecraftGame::mXuid size (chat command)"),
    (0x18022E3E6, 0x0290, "MinecraftGame::mXuid capacity (chat command)"),
    # Item's virtual functions from getMaxDamage on moved one place up (checked on the pickaxe and armor classes):
    # 35 getMaxDamage (reads Item+0x160), 36 getAttackDamage, 57 getArmorValue.
    (0x18003C17F, 0x0118, "Item::getMaxDamage vt+0x118 (HUD durability, ToolSaver)"),
    (0x18014DE62, 0x0120, "Item::getAttackDamage vt+0x120 (InvCleaner)"),
    (0x18014EA0A, 0x0120, "Item::getAttackDamage vt+0x120 (InvCleaner)"),
    (0x18014F236, 0x0120, "Item::getAttackDamage vt+0x120 (InvCleaner)"),
    (0x1801C7FEA, 0x0120, "Item::getAttackDamage vt+0x120 (Killaura weapon choice)"),
    (0x18014F8DF, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151487, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x18015154E, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151758, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x18015181D, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151902, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x1801519C7, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151AD7, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151B9C, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151C80, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151D45, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151E4F, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151F14, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180151FF9, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x1801520BE, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x1801521E0, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x1801522A5, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x18015238D, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x180152452, 0x01C8, "Item::getArmorValue vt+0x1c8 (InvCleaner)"),
    (0x18015D8C7, 0x01C8, "Item::getArmorValue vt+0x1c8 (AutoArmor)"),
    (0x18015D98E, 0x01C8, "Item::getArmorValue vt+0x1c8 (AutoArmor)"),
    (0x18015DBE6, 0x01C8, "Item::getArmorValue vt+0x1c8 (AutoArmor)"),
    (0x18015DE53, 0x01C8, "Item::getArmorValue vt+0x1c8 (AutoArmor)"),
    (0x18015E6A0, 0x01C8, "Item::getArmorValue vt+0x1c8 (AutoArmor)"),
    (0x18015E913, 0x01C8, "Item::getArmorValue vt+0x1c8 (AutoArmor)"),
    # Actor's own getArmorValue
    (0x18013757B, 0x04D8, "Actor::getArmorValue vt+0x4d8 (HideAndSeekTool)"),
]

# Null-safety guards & small ABI fixes:
# (insn_va, expected_bytes_hex, replacement_bytes_hex, label)
NULL_SAFETY_GUARDS = [
    # Blink kept 128 bytes of each movement packet; they are longer now, and own other memory. LagSwitch holds the finished bytes
    # for it instead (lagswitch_26_71.h), so the client's sender lets them pass.
    (0x1800AE529, "e91101000090", "Blink: packets go on to where LagSwitch keeps them"),
    (0x1800AE56C, "e91105000090", "Blink: nothing to keep while Freecam drops the movement"),
    # GameMode::attack is function 15: its place, 0x78, only just fits in one byte. Same instructions, with room to grow:
    # xchg r8,rax; push rdi; pop rcx; mov rdx,r14; mov rax,[rdi]; call [rax+0x78]
    (0x1801B9B10, "499057594c89f2488b07ff9078000000", "GameMode::attack call with a four byte place (AutoClicker)"),
    (0x1801C2D12, "499057594c89f2488b07ff9078000000", "GameMode::attack call with a four byte place (TriggerBot)"),
    (0x18007AA3F, "31c0c3", "Sig #0 unresolved tail jmp rax -> xor eax,eax; ret"),
    (0x1800260A2, "31c090", "Sig #9 (site B) unresolved call r15 -> xor eax,eax; nop"),
    (0x180025C80, "c3", "Sig #9 textured Mesh::renderMesh wrapper -> immediate ret"),
    (0x180124AC2, "90909090", "Sig #111 unresolved: keep 0 instead of 0+6 (NoRender BlockOverlay crash)"),
    (0x1801D9317, "e90c04000090", "Sig #121 unresolved: HUD always skips Show Biome (crashed calling 0)"),
    (0x18009ED20, "c3", "ToggleSounds click: Level vt+0x5e8 is another function on 26.71 (crashed) -> skip"),
    (0x180040CD3, "41b8d0000000", "InventoryAction::ctor memset 0xd0 (preserve mFromItem/mToItem ItemStack::vtable)"),
    (0x1801B4A00, "c3", "Sig #91 unresolved Reach patcher -> immediate ret"),
    # Sig #104 (part of Swing's animation option) is unresolved: the "read the original bytes" helper returned null and
    # Swing read through it. Hand back harmless readable bytes ("iron_sword") instead; the null address is never patched.
    (0x1801209C9, "41b978020000", "MinecraftGame::mXuid +0x278 (Jamaica)"),
    (0x180189BEB, "41b978020000", "MinecraftGame::mXuid +0x278 (Spammer)"),
    (0x1801A8CF1, "41b978020000", "MinecraftGame::mXuid +0x278 (chat sender 0x1801a8a80)"),
    (0x1801AD70C, "41b978020000", "MinecraftGame::mXuid +0x278 (Crasher)"),
    (0x180233449, "b878020000", "MinecraftGame::mXuid +0x278 (command 0x1802318a0)"),
    (0x180278D59, "ba78020000", "MinecraftGame::mXuid +0x278 (command 0x180276720)"),
    (0x18022E3F0, "4881c378020000", "MinecraftGame::mXuid +0x278 (command 0x18022e020)"),
    (0x18010B4FC, "4881c148040000", "ClientInstance view matrix +0x448 (Tracer)"),
    (0x180139D63, "4881c148040000", "ClientInstance view matrix +0x448 (ItemESP)"),
    # Login builder handler, with CustomSkin on: the skin is one pointer away now, not two, and its flags moved (the
    # game sends TrustedSkin when byte +0x1e8 is 2, PremiumSkin from +0x1e9)
    # Actor::getAttribute compares names, and the game keeps those as {hash, text, length} now, not as a std::string: it never
    # found any, so health and hunger could not be read (seen in the running game on 2026-12-30: -1 for everyone)
    (0x18007A2B2, "483b7218", "Actor::getAttribute: length of the attribute's name +0x18"),
    (0x18007A2BD, "ebc6", "Actor::getAttribute: the text is always behind a pointer"),
    (0x1800A95A0, "4889f7", "login handler: skin object is reached directly (mov rdi, [rsi] -> mov rdi, rsi)"),
    (0x1800A95A8, "c687e801000002", "SerializedSkin trusted flag +0x1e8"),
    (0x1800A95AF, "0f1f00", "login handler: skin object is reached directly (mov rsi, [rsi] -> nop)"),
    (0x1800A95B2, "c686e901000001", "SerializedSkin premium flag +0x1e9"),
    # CustomSkin turns four hooks on and off; the one for ZipPackAccessStrategy::isTrusted (sig #65) is never created,
    # so test the hook object itself. (It never held a null target: an object is only made for a found address.)
    (0x1801D1A5A, "4885c07408488b08", "CustomSkin::onEnable: same test for the first hook"),
    (0x1801D1BEB, "4885c07408488b08", "CustomSkin::onDisable: same test for the first hook"),
    (0x1801D1A6E, "4885c07408488b08", "CustomSkin::onEnable: skip the hook that was never created"),
    (0x1801D1BFF, "4885c07408488b08", "CustomSkin::onDisable: skip the hook that was never created"),
    (0x180002E79, "eb16488d3580dc3200eb0d90909090909090909090909090", "Swing: helper returns readable bytes for a missing address"),
    (0x1800452C2, "31c0c3", "Sig #95 unresolved tail jmp rax -> xor eax,eax; ret"),
    (0x1800100BA, "31c090909090", "Sig #97 unresolved call [rip+...] -> xor eax,eax; nop*4"),
    (0x18003B082, "31c0c3", "Sig #98 unresolved tail jmp rax -> xor eax,eax; ret"),
    (0x1800493F5, "31c0c3", "Sig #110 unresolved tail jmp rax -> xor eax,eax; ret"),
    (0x180188752, "31c090909090", "Sig #114 unresolved call [rip+...] -> xor eax,eax; nop*4"),
    (0x18004D0C1, "31c090909090", "Sig #115 unresolved call [rip+...] -> xor eax,eax; nop*4"),
    (0x1800498DD, "31c0", "Sig #120 unresolved call rdi -> xor eax,eax"),
    # Hook [72] (MinecraftUIRenderContext::drawText, 0x180057300) expects const std::string& whereas the game's vt+0x28 takes string_view
    (0x1800A71B4, "9090909090", "Skip Hook [72] (drawText std::string->string_view ABI change)"),
    # PlayerAuthInputPacket::mYHeadRot is +0x50 (+0x44 is mPosDelta.x!)
    (0x180103451, "f3440f114650", "PlayerAuthInputPacket::mYHeadRot +0x50 (0x180103451)"),
    (0x1801B938A, "f30f114650", "PlayerAuthInputPacket::mYHeadRot +0x50 (0x1801b938a)"),
    (0x1801C3F21, "f30f114650", "PlayerAuthInputPacket::mYHeadRot +0x50 (BowAimbot)"),
    (0x1801C87D6, "f30f114650", "PlayerAuthInputPacket::mYHeadRot +0x50 (Killaura)"),
    # BiomeSource::getBiome (see LocateCommand):
    (0x18004C52F, "ff5060", "BiomeSource::getBiome vt+0x60 (fixes .locate <biome>)"),
    # Options::getOption: max OptionID 0x344, array base +0x20:
    (0x180034500, "81fa44030000", "Options::getOption max ID 0x344"),
    (0x18003450A, "488b44c120", "Options::getOption array base +0x20"),
    # GameData::init Win32WindowController::mWindowState (2nd vtable @ +0x08, mEventHandler @ +0x10; see WndProc `mov r13, [r15+0x18]`):
    (0x18009E87D, "488b7018", "GameData::init Win32WindowController::mWindowState +0x18 (fixes instant crash)"),
]

# EnTT MoveInputComponent (type hash 0x018b1887, stride 0x64) 128-entry dense page math
ENTT_MOVEINPUT_PAGE_PATCHES = [
    (0x1800A8CC8, "2580ff0300", "MoveInputComponent 128-entry page: and eax, 0x3fc00"),
    (0x1800A8CD1, "c1e804", "MoveInputComponent 128-entry page: shr eax, 7"),
    (0x1800A8CD4, "81e27f000000", "MoveInputComponent 128-entry page: and edx, 0x3ff"),
    (0x1801632BC, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x1801632C2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x1801632C9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18016339C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x1801633A2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x1801633A9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18016342C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x180163432, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x180163439, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18016BC70, "2580ff0300", "MoveInputComponent 128-entry page: and eax, 0x3fc00"),
    (0x18016BC79, "c1e804", "MoveInputComponent 128-entry page: shr eax, 7"),
    (0x18016BC7C, "4181e07f000000", "MoveInputComponent 128-entry page: and r8d, 0x3ff"),
    (0x18016FB4C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18016FB52, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18016FB59, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18016FC0C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18016FC12, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18016FC19, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18016FCBC, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18016FCC2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18016FCC9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18016FD6B, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18016FD71, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18016FD78, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x1801703F8, "2580ff0300", "MoveInputComponent 128-entry page: and eax, 0x3fc00"),
    (0x180170401, "c1e804", "MoveInputComponent 128-entry page: shr eax, 7"),
    (0x180170404, "81e27f000000", "MoveInputComponent 128-entry page: and edx, 0x3ff"),
    (0x180174F58, "2580ff0300", "MoveInputComponent 128-entry page: and eax, 0x3fc00"),
    (0x180174F61, "c1e804", "MoveInputComponent 128-entry page: shr eax, 7"),
    (0x180174F64, "81e27f000000", "MoveInputComponent 128-entry page: and edx, 0x3ff"),
    (0x18017CEFC, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18017CF02, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18017CF09, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18017CFBC, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18017CFC2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18017CFC9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18017D37C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18017D382, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18017D389, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18017D59C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18017D5A2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18017D5A9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18017DDEC, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18017DDF2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18017DDF9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18017DFBC, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18017DFC2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18017DFC9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x18017E08C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x18017E092, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x18017E099, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x1801B590C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x1801B5912, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x1801B5919, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x1801B59BC, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x1801B59C2, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x1801B59C9, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
    (0x1801B5B4C, "81e280ff0300", "MoveInputComponent 128-entry page: and edx, 0x3fc00"),
    (0x1801B5B52, "c1ea04", "MoveInputComponent 128-entry page: shr edx, 7"),
    (0x1801B5B59, "257f000000", "MoveInputComponent 128-entry page: and eax, 0x3ff"),
]


def va_to_file_off(pe: pefile.PE, va: int) -> int:
    rva = va - B_BASE
    off = pe.get_offset_from_rva(rva)
    if off is None:
        raise ValueError(f"Cannot map VA {hex(va)} to file offset")
    return off


def collect_reloc_ranges(pe: pefile.PE):
    ranges = []
    if hasattr(pe, "DIRECTORY_ENTRY_BASERELOC"):
        for block in pe.DIRECTORY_ENTRY_BASERELOC:
            for entry in block.entries:
                if entry.type == 0:
                    continue
                size = 8 if entry.type == 10 else 4
                off = pe.get_offset_from_rva(entry.rva)
                if off is not None:
                    ranges.append((off, off + size))
    return ranges


def check_no_reloc_overlap(reloc_ranges, off: int, length: int, label: str):
    end = off + length
    for rs, re_ in reloc_ranges:
        if off < re_ and rs < end:
            raise RuntimeError(
                f"Relocation conflict! Patch '{label}' at file 0x{off:x}..0x{end:x} "
                f"overlaps .reloc entry 0x{rs:x}..0x{re_:x}"
            )


def patch_bytes(buf: bytearray, reloc_ranges, off: int, expected: bytes | None, replacement: bytes, label: str, log: list):
    """expected None: the place must still be as it is in the original client."""
    if expected is None:
        expected = ORIGINAL[off:off + len(replacement)]
    assert len(expected) == len(replacement), f"Length mismatch on {label}"
    check_no_reloc_overlap(reloc_ranges, off, len(replacement), label)
    actual = bytes(buf[off:off + len(expected)])
    if actual != expected:
        raise RuntimeError(
            f"Byte mismatch on '{label}' at file 0x{off:x}: "
            f"expected {expected.hex()}, found {actual.hex()}"
        )
    buf[off:off + len(replacement)] = replacement
    log.append({
        "file_off": hex(off),
        "length": len(replacement),
        "old_hex": expected.hex(),
        "new_hex": replacement.hex(),
        "label": label,
    })


def find_number(md: Cs, code: bytes, va: int):
    """Where the four byte number of an instruction is, counted from its start: its offset, or else its constant."""
    insn = next(md.disasm(bytes(code[:15]), va), None)
    if insn is None:
        raise RuntimeError(f"Failed to disassemble at {hex(va)}")
    values = [o.mem.disp for o in insn.operands if o.type == X86_OP_MEM and o.mem.base != X86_REG_RIP]
    for value in values + [o.imm for o in insn.operands if o.type == X86_OP_IMM]:
        needle = struct.pack("<I", value & 0xFFFFFFFF)
        if not -128 <= value < 128 and insn.bytes.count(needle) == 1:
            return insn.bytes.index(needle), insn
    raise RuntimeError(f"No four byte number at {hex(va)} ({insn.mnemonic} {insn.op_str})")


def build_resolver_patch(body_start_va: int, post_scan_va: int, mc_rva: int | None) -> bytes:
    avail = post_scan_va - body_start_va
    if avail < 20:
        raise RuntimeError(f"Resolver body too small ({avail} bytes) at {hex(body_start_va)}")

    code = bytearray()
    if mc_rva is not None:
        assert 0 < mc_rva < 0x7FFFFFFF, f"Unexpected mc_rva {hex(mc_rva)}"
        code += b"\x31\xC9"
        call_next_va = body_start_va + len(code) + 6
        iat_disp = IAT_GETMODULEHANDLEW_VA - call_next_va
        code += b"\xFF\x15" + struct.pack("<i", iat_disp)
        code += b"\x48\x05" + struct.pack("<i", mc_rva)
    else:
        code += b"\x31\xC0"

    jmp_next_va = body_start_va + len(code) + 5
    jmp_disp = post_scan_va - jmp_next_va
    code += b"\xE9" + struct.pack("<i", jmp_disp)

    assert len(code) <= avail, f"Patch overflow ({len(code)} > {avail}) at {hex(body_start_va)}"
    code += b"\x90" * (avail - len(code))
    return bytes(code)


def main():
    if not os.path.exists(SRC_DLL):
        sys.exit(f"Missing source DLL: {SRC_DLL}")
    if not os.path.exists(DUMP_JSON):
        sys.exit(f"Missing RE dump JSON: {DUMP_JSON}")

    global ORIGINAL
    ORIGINAL = raw = open(SRC_DLL, "rb").read()
    if hashlib.sha256(raw).hexdigest() != ORIGINAL_SHA256:
        sys.exit("original_client.dll is not the file this script was written for")
    buf = bytearray(raw)
    pe = pefile.PE(data=raw)
    reloc_ranges = collect_reloc_ranges(pe)
    dump = json.load(open(DUMP_JSON, "r", encoding="utf-8"))
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    md.detail = True

    manifest = {
        "source_dll": os.path.basename(SRC_DLL),
        "output_dll": os.path.basename(OUT_DLL),
        "target_mc_version": "1.26.7101.0 (26.71)",
        "counts": {},
        "version_check": [],
        "companion_offsets": [],
        "get_local_player_vt": [],
        "client_instance_members": [],
        "signature_resolvers": [],
        "null_safety_guards": [],
        "entt_page_patches": [],
    }

    # 1. Version check: isVersion(26, 7)
    ver_off = va_to_file_off(pe, 0x1801EA585)
    patch_bytes(
        buf, reloc_ranges, ver_off,
        None,
        bytes.fromhex("ba07000000"),
        "MainThread isVersion(26, 7)",
        manifest["version_check"],
    )

    # 1b. GameData::init mClientInstances std::map node pointer offset (+0x40; see MG vt+0x208 `mov rcx, [rbx+0x40]`)
    map_node_off = va_to_file_off(pe, 0x18009E8FB)
    patch_bytes(
        buf, reloc_ranges, map_node_off,
        None,
        bytes.fromhex("488b4140"),
        "GameData::init mClientInstances map node ClientInstance* +0x40 @ 0x18009e8fb",
        manifest["companion_offsets"],
    )

    # 1c. MinecraftUIRenderContext::vtable (MC+0x10508d20): drawText(string_view) @ +0x28, drawText(string&&) @ +0x30,
    #     flushText @ +0x38, drawImage @ +0x40, drawNineslice @ +0x48, getTexture @ +0x100.
    for va, new_hex, lbl in [
        (0x1800A71F3, "4c8b7740", "Hook [73] MinecraftUIRenderContext::drawImage vt+0x40"),
        (0x1800A725C, "488b7f48", "Hook [74] MinecraftUIRenderContext::drawNineslice vt+0x48"),
        (0x18000BF1A, "488b4038", "DrawUtils::flushText vt+0x38"),
        (0x18000C2E9, "4c8b5130", "DrawUtils::drawText vt+0x30 (std::string&& overload)"),
        (0x18000E0E5, "ff9000010000", "DrawUtils::getTexture vt+0x100"),
    ]:
        patch_bytes(
            buf, reloc_ranges, va_to_file_off(pe, va),
            None, bytes.fromhex(new_hex),
            f"{lbl} @ {hex(va)}",
            manifest["companion_offsets"],
        )

    # 2. Numbers in single instructions
    for insn_va, number, label in CURRENT_NUMBERS:
        off = va_to_file_off(pe, insn_va)
        at, insn = find_number(md, buf[off:off + 15], insn_va)
        patch_bytes(
            buf, reloc_ranges, off + at,
            None,
            struct.pack("<i", number),
            f"{label} @ {hex(insn_va)} ({insn.mnemonic} {insn.op_str})",
            manifest["companion_offsets"],
        )

    # 3. All unique ClientInstance::getLocalPlayer() inline sites (vt+0x68)
    seen_glp_offs = set()
    for site in dump["client_instance_getlocalplayer_patch_sites"]:
        disp_off = int(site["disp_file_off"], 16)
        if disp_off in seen_glp_offs:
            continue
        seen_glp_offs.add(disp_off)
        disp_sz = site["disp_size"]
        if disp_sz != 4:
            raise RuntimeError(f"Unexpected disp_size {disp_sz} at {site}")
        patch_bytes(
            buf, reloc_ranges, disp_off, None, struct.pack("<i", 0x68),
            f"ClientInstance::getLocalPlayer vt+0x68 @ {site['insn_va']}",
            manifest["get_local_player_vt"],
        )

    # 4. All unique direct g_ClientInstance member access sites
    seen_ci_offs = set()
    for site in dump["client_instance_member_access_sites"]:
        number = int(site["member_offset"], 16)
        disp_off = int(site["disp_file_off"], 16)
        if disp_off in seen_ci_offs:
            continue
        seen_ci_offs.add(disp_off)
        disp_sz = site["disp_size"]
        if disp_sz != 4:
            raise RuntimeError(f"Unexpected disp_size {disp_sz} at {site}")
        patch_bytes(
            buf, reloc_ranges, disp_off,
            None,
            struct.pack("<i", number),
            f"ClientInstance +0x{number:x} @ {site['insn_va']}",
            manifest["client_instance_members"],
        )

    # 5. All 128 signature resolver stubs patched in-place (SEH/cookie-preserving)
    resolved_sig_count = 0
    zeroed_sig_count = 0
    for sig in dump["signatures"]:
        idx = sig["idx"]
        status = sig["status"]
        mc_rva = None
        source_note = None

        if idx in EXTRA_RESOLVED_SIGS:
            mc_rva, source_note = EXTRA_RESOLVED_SIGS[idx]
        elif status in ("exact_unique", "relaxed_unique", "body_anchor_unique", "relaxed_body_unique"):
            mc_rva = int(sig["rvas"][0], 16)
            source_note = f"{status} ({hex(mc_rva)})"
        else:
            mc_rva = None
            source_note = f"unresolved ({status}) -> cleanly return 0"

        res_va = int(sig["resolver_va"], 16)
        end_va = int(sig["resolver_end_va"], 16)
        scan_va = int(sig["scan_call_va"], 16)
        res_off = va_to_file_off(pe, res_va)
        insns = list(md.disasm(bytes(buf[res_off:res_off + (end_va - res_va)]), res_va))

        cookie_idx = None
        for i, insn in enumerate(insns[:7]):
            if insn.mnemonic == "mov" and insn.op_str.endswith(", rax") and "qword ptr [rsp +" in insn.op_str:
                cookie_idx = i
                break
        if cookie_idx is None:
            raise RuntimeError(f"Could not find cookie store in resolver stub #{idx} @ {hex(res_va)}")

        body_start_va = insns[cookie_idx + 1].address
        post_scan_va = scan_va + 5
        body_off = va_to_file_off(pe, body_start_va)
        avail = post_scan_va - body_start_va
        new_body = build_resolver_patch(body_start_va, post_scan_va, mc_rva)

        check_no_reloc_overlap(reloc_ranges, body_off, avail, f"Sig #{idx} resolver")
        buf[body_off:body_off + avail] = new_body

        if mc_rva is not None:
            resolved_sig_count += 1
        else:
            zeroed_sig_count += 1

        manifest["signature_resolvers"].append({
            "sig_idx": idx,
            "hash_key": sig["hash_key"],
            "resolver_va": hex(res_va),
            "body_start_va": hex(body_start_va),
            "post_scan_va": hex(post_scan_va),
            "mc_26_71_rva": hex(mc_rva) if mc_rva is not None else None,
            "note": source_note,
        })

    # 6. Null-safety guards & ABI patches
    for insn_va, new_hex, label in NULL_SAFETY_GUARDS:
        off = va_to_file_off(pe, insn_va)
        patch_bytes(
            buf, reloc_ranges, off,
            None,
            bytes.fromhex(new_hex),
            f"{label} @ {hex(insn_va)}",
            manifest["null_safety_guards"],
        )

    # 6a. MoveInputComponent EnTT 128-entry page math (21 lookup sites x 3 instructions)
    for insn_va, new_hex, label in ENTT_MOVEINPUT_PAGE_PATCHES:
        off = va_to_file_off(pe, insn_va)
        patch_bytes(
            buf, reloc_ranges, off,
            None,
            bytes.fromhex(new_hex),
            f"{label} @ {hex(insn_va)}",
            manifest["entt_page_patches"],
        )

    # 6b. Universal VirtualProtect / invalid-pointer guards on the client's memory helpers
    memcpy_va = 0x1802F5520
    stub_a_va = 0x180002E04
    stub_a_jmp_rel = memcpy_va - (stub_a_va + 9)
    stub_a_bytes = b"\x85\xC0\x74\x05\xE9" + struct.pack("<i", stub_a_jmp_rel) + b"\xC3"
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, stub_a_va),
        b"\xCC" * len(stub_a_bytes), stub_a_bytes,
        "VirtualProtect-checked memcpy stub A @ 0x180002e04",
        manifest["null_safety_guards"],
    )
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x180002D21),
        None,
        b"\xE8" + struct.pack("<i", stub_a_va - (0x180002D21 + 5)),
        "readBytes (0x180002cd0) -> VirtualProtect-checked memcpy stub A",
        manifest["null_safety_guards"],
    )
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x180002DC1),
        None,
        b"\xE8" + struct.pack("<i", stub_a_va - (0x180002DC1 + 5)),
        "patchBytes (0x180002d70) -> VirtualProtect-checked memcpy stub A",
        manifest["null_safety_guards"],
    )
    stub_b_va = 0x18008BB00
    stub_b_jmp_rel = memcpy_va - (stub_b_va + 19)
    stub_b_bytes = (
        b"\x48\x85\xD2"
        b"\x7E\x0E"
        b"\x48\x81\xFA\x00\x00\x01\x00"
        b"\x72\x05"
        b"\xE9" + struct.pack("<i", stub_b_jmp_rel) +
        b"\xC3"
    )
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, stub_b_va),
        b"\x90" * len(stub_b_bytes), stub_b_bytes,
        "Pointer-validated memcpy stub B for saveBytes @ 0x18008bb00",
        manifest["null_safety_guards"],
    )
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x180002E63),
        None,
        b"\xE8" + struct.pack("<i", stub_b_va - (0x180002E63 + 5)),
        "saveBytes (0x180002e10) -> pointer-validated memcpy stub B",
        manifest["null_safety_guards"],
    )

    # 6c. Bridge ScreenContext::flushMesh & flushMeshWithTexture -> the game's MeshHelpers::renderMeshImmediately
    #     Untextured: MC+0x05E1A030, Textured: MC+0x05E1A450
    def emit_je_rel32(code: bytearray, base_va: int, target_va: int):
        next_va = base_va + len(code) + 6
        code += b"\x0F\x84" + struct.pack("<i", target_va - next_va)

    def emit_jmp_rel32(code: bytearray, base_va: int, target_va: int):
        next_va = base_va + len(code) + 5
        code += b"\xE9" + struct.pack("<i", target_va - next_va)

    def emit_call_getmod_add(code: bytearray, base_va: int, mc_rva: int):
        code += b"\x31\xC9"
        next_va = base_va + len(code) + 6
        code += b"\xFF\x15" + struct.pack("<i", IAT_GETMODULEHANDLEW_VA - next_va)
        code += b"\x48\x05" + struct.pack("<i", mc_rva)

    untex_va, untex_end = 0x180037962, 0x1800379E5
    u_code = bytearray()
    u_code += b"\x48\x89\xD6"
    u_code += b"\x48\x89\xCF"
    u_code += b"\x4C\x89\xC3"
    u_code += b"\x48\x85\xFF"
    emit_je_rel32(u_code, untex_va, untex_end)
    u_code += b"\x48\x85\xDB"
    emit_je_rel32(u_code, untex_va, untex_end)
    emit_call_getmod_add(u_code, untex_va, 0x05E1A030)
    u_code += b"\x0F\x57\xF6"
    u_code += b"\x0F\x11\x74\x24\x40"
    u_code += b"\x0F\x11\x74\x24\x50"
    u_code += b"\x48\x89\xF9"
    u_code += b"\x48\x89\xF2"
    u_code += b"\x49\x89\xD8"
    u_code += b"\x4C\x8D\x4C\x24\x40"
    u_code += b"\xFF\xD0"
    emit_jmp_rel32(u_code, untex_va, untex_end)
    assert len(u_code) <= (untex_end - untex_va)
    u_code += b"\x90" * ((untex_end - untex_va) - len(u_code))
    untex_off = va_to_file_off(pe, untex_va)
    patch_bytes(
        buf, reloc_ranges, untex_off,
        bytes(raw[untex_off:untex_off + len(u_code)]), bytes(u_code),
        "Bridge ScreenContext::flushMesh (0x180037930) -> MC 26.71 MeshHelpers::renderMeshImmediately (0x5e1a030)",
        manifest["null_safety_guards"],
    )

    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x18000E2A9),
        None,
        bytes.fromhex("4c8d4db0"),
        "DrawUtils::drawImage pass TexturePtr* (lea r9, [rbp-0x50]) to flushMeshWithTexture @ 0x18000e2a9",
        manifest["companion_offsets"],
    )

    tex_va, tex_end = 0x180037A64, 0x180037AED
    t_code = bytearray()
    t_code += b"\x48\x89\xD6"
    t_code += b"\x48\x89\xCF"
    t_code += b"\x4D\x89\xC6"
    t_code += b"\x4C\x89\xCB"
    t_code += b"\x48\x85\xFF"
    emit_je_rel32(t_code, tex_va, tex_end)
    t_code += b"\x4D\x85\xF6"
    emit_je_rel32(t_code, tex_va, tex_end)
    t_code += b"\x48\x85\xDB"
    emit_je_rel32(t_code, tex_va, tex_end)
    emit_call_getmod_add(t_code, tex_va, 0x05E1A450)
    t_code += b"\x48\x89\x5C\x24\x30"
    t_code += b"\x48\x8D\x4C\x24\x30"
    t_code += b"\x48\x89\x4C\x24\x38"
    t_code += b"\x48\x83\xC1\x08"
    t_code += b"\x48\x89\x4C\x24\x40"
    t_code += b"\x0F\x57\xF6"
    t_code += b"\x0F\x11\x74\x24\x50"
    t_code += b"\x0F\x11\x74\x24\x60"
    t_code += b"\x48\x8D\x4C\x24\x50"
    t_code += b"\x48\x89\x4C\x24\x20"
    t_code += b"\x48\x89\xF9"
    t_code += b"\x48\x89\xF2"
    t_code += b"\x4D\x89\xF0"
    t_code += b"\x4C\x8D\x4C\x24\x38"
    t_code += b"\xFF\xD0"
    emit_jmp_rel32(t_code, tex_va, tex_end)
    assert len(t_code) <= (tex_end - tex_va)
    t_code += b"\x90" * ((tex_end - tex_va) - len(t_code))
    tex_off = va_to_file_off(pe, tex_va)
    patch_bytes(
        buf, reloc_ranges, tex_off,
        bytes(raw[tex_off:tex_off + len(t_code)]), bytes(t_code),
        "Bridge ScreenContext::flushMeshWithTexture (0x180037a30) -> MC 26.71 MeshHelpers::renderMeshImmediately (0x5e1a450)",
        manifest["null_safety_guards"],
    )

    # 6d. Unify the client's ::operator new (0x1802be4f0) and ::operator delete (0x1802be540)
    #     with the game's InternalHeap::alloc (0x00BC4A90) / InternalHeap::free (0x00BC4AD0)
    def build_mc_tail_jmp(mc_rva: int) -> bytes:
        return (
            b"\x65\x48\x8B\x04\x25\x60\x00\x00\x00"
            b"\x48\x8B\x40\x10"
            b"\x48\x05" + struct.pack("<i", mc_rva) +
            b"\xFF\xE0"
        )

    op_new_va = 0x1802BE4F0
    op_new_off = va_to_file_off(pe, op_new_va)
    op_new_stub = build_mc_tail_jmp(0x00BC4A90)
    patch_bytes(
        buf, reloc_ranges, op_new_off,
        bytes(raw[op_new_off:op_new_off + len(op_new_stub)]), op_new_stub,
        "Unify the client's ::operator new (0x1802be4f0) -> MC 26.71 InternalHeap::alloc (0xbc4a90)",
        manifest["null_safety_guards"],
    )

    op_del_stub_va = 0x18008BB20
    op_del_stub = build_mc_tail_jmp(0x00BC4AD0)
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, op_del_stub_va),
        b"\x90" * len(op_del_stub), op_del_stub,
        "MC 26.71 InternalHeap::free tail-call stub @ 0x18008bb20 (MC+0xbc4ad0)",
        manifest["null_safety_guards"],
    )
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x1802BE540),
        None,
        b"\xE9" + struct.pack("<i", op_del_stub_va - (0x1802BE540 + 5)),
        "Unify the client's ::operator delete (0x1802be540) -> MC 26.71 InternalHeap::free stub @ 0x18008bb20",
        manifest["null_safety_guards"],
    )

    # 6e. Null-safe getRakNetConnector() helper @ 0x18008bb40:
    #     In MC 1.26.7101.0 (26.71), Mojang removed RakNetConnector from RemoteConnectorComposite
    #     (ClientNetworkSystem::ctor allocates a 0x98-byte RemoteConnectorComposite with only NetherNetConnector @ +0x90).
    #     All 11 callers check `test rax, rax; je <bail>` and handle NULL cleanly.
    rak_helper_va = 0x18008BB40
    rak_helper = b"\x31\xC0\xC3"  # xor eax, eax; ret
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, rak_helper_va),
        b"\x90" * len(rak_helper), rak_helper,
        "Null-safe getRakNetConnector() -> return NULL (the game has no RakNetConnector) @ 0x18008bb40",
        manifest["null_safety_guards"],
    )

    def patch_buf_exact(va: int, new_code: bytes, label: str):
        # starts with "mov rax, [client instance + number]", and the number was already made current above
        off = va_to_file_off(pe, va); end = off + len(new_code)
        assert buf[off:off + 3] == ORIGINAL[off:off + 3] and buf[off + 7:end] == ORIGINAL[off + 7:end], f"{label}: changed before"
        patch_bytes(buf, reloc_ranges, off, bytes(buf[off:end]), new_code, f"{label} @ {hex(va)}", manifest["companion_offsets"])

    # Site 1: TargetUtils::isValidTarget (0x180001629..0x180001644, 27B)
    s1_va = 0x180001629
    s1 = bytearray()
    s1 += b"\xE8" + struct.pack("<i", rak_helper_va - (s1_va + 5))
    s1 += b"\x48\x85\xC0"
    s1 += b"\x75\x04"
    s1 += b"\x31\xC9"
    s1 += b"\xEB" + struct.pack("<b", 0x180001652 - (s1_va + 14))
    s1 += b"\x48\x8D\x88\x30\x05\x00\x00"
    s1 += b"\x90" * (27 - len(s1))
    patch_buf_exact(
        s1_va,
        bytes(s1),
        "Site 1 TargetUtils Hive serverIp check -> getRakNetConnector + 0x530",
    )

    # Sites 2, 3, 4: DrawUtils server checks (22B each)
    for va, bail_va, lbl in [
        (0x18000F057, 0x18000F0BE, "Site 2 DrawUtils server check #1"),
        (0x18000F333, 0x18000F39E, "Site 3 DrawUtils server check #2"),
        (0x18000F3FB, 0x18000F46C, "Site 4 DrawUtils server check #3"),
    ]:
        c = bytearray()
        c += b"\xE8" + struct.pack("<i", rak_helper_va - (va + 5))
        c += b"\x48\x89\xC7"
        c += b"\x48\x85\xFF"
        c += b"\x74" + struct.pack("<b", bail_va - (va + 13))
        c += b"\x90" * (22 - len(c))
        patch_buf_exact(va, bytes(c), f"{lbl} -> getRakNetConnector")

    # Site 5: GameData ping/connections (0x18009d04f..0x18009d065, 22B)
    s5_va = 0x18009D04F
    s5 = bytearray()
    s5 += b"\xE8" + struct.pack("<i", rak_helper_va - (s5_va + 5))
    s5 += b"\x48\x85\xC0"
    s5 += b"\x0F\x84" + struct.pack("<i", 0x18009D11B - (s5_va + 14))
    s5 += b"\x90" * (22 - len(s5))
    patch_buf_exact(
        s5_va,
        bytes(s5),
        "Site 5 GameData ping/connections -> getRakNetConnector",
    )

    # Site 6: ServerIP HUD (0x1801d74cd..0x1801d74e3, 22B)
    s6_va = 0x1801D74CD
    s6 = bytearray()
    s6 += b"\xE8" + struct.pack("<i", rak_helper_va - (s6_va + 5))
    s6 += b"\x48\x89\xC3"
    s6 += b"\x48\x85\xDB"
    s6 += b"\x0F\x84" + struct.pack("<i", 0x1801DAD53 - (s6_va + 17))
    s6 += b"\x90" * (22 - len(s6))
    patch_buf_exact(
        s6_va,
        bytes(s6),
        "Site 6 ServerIP HUD -> getRakNetConnector",
    )

    # Site 7: .server command (0x18022ed61..0x18022ed77, 22B)
    s7_va = 0x18022ED61
    s7 = bytearray()
    s7 += b"\xE8" + struct.pack("<i", rak_helper_va - (s7_va + 5))
    s7 += b"\x48\x89\xC7"
    s7 += b"\x48\x85\xFF"
    s7 += b"\x74" + struct.pack("<b", 0x18022EDAF - (s7_va + 13))
    s7 += b"\x90" * (22 - len(s7))
    patch_buf_exact(
        s7_va,
        bytes(s7),
        "Site 7 .server command -> getRakNetConnector",
    )

    # Site 8: ServerIP/Port check (0x1801d7481..0x1801d7497, 22B)
    s8_va = 0x1801D7481
    s8 = bytearray()
    s8 += b"\xE8" + struct.pack("<i", rak_helper_va - (s8_va + 5))
    s8 += b"\x48\x85\xC0"
    s8 += b"\x75\x05"
    s8 += b"\x45\x31\xF6"
    s8 += b"\xEB" + struct.pack("<b", 0x1801D749E - (s8_va + 15))
    s8 += b"\x90" * (22 - len(s8))
    patch_buf_exact(
        s8_va,
        bytes(s8),
        "Site 8 ServerIP/Port check -> getRakNetConnector",
    )

    # Site 9: Server check @ 0x18023f3e7..0x18023f3fd (22B)
    s9_va = 0x18023F3E7
    s9 = bytearray()
    s9 += b"\xE8" + struct.pack("<i", rak_helper_va - (s9_va + 5))
    s9 += b"\x48\x85\xC0"
    s9 += b"\x0F\x84" + struct.pack("<i", 0x18023F4BD - (s9_va + 14))
    s9 += b"\x90" * (22 - len(s9))
    patch_buf_exact(
        s9_va,
        bytes(s9),
        "Site 9 Server check -> getRakNetConnector",
    )

    # Sites 10 & 11: Waypoints server checks @ 0x180254531 & 0x18025530b (22B)
    for va, bail_va, lbl in [
        (0x180254531, 0x180254639, "Site 10 Waypoints server check #1"),
        (0x18025530B, 0x180255413, "Site 11 Waypoints server check #2"),
    ]:
        c = bytearray()
        c += b"\x48\x89\xC8"
        c += b"\xE8" + struct.pack("<i", rak_helper_va - (va + 8))
        c += b"\x48\x85\xC0"
        c += b"\x0F\x84" + struct.pack("<i", bail_va - (va + 17))
        c += b"\x90" * (22 - len(c))
        patch_buf_exact(va, bytes(c), f"{lbl} -> getRakNetConnector")

    # RakNetConnector members across Sites 2-11:
    for insn_va, number, label in [
        (0x18000F06D, 0x540, "RakNetConnector::mServerIp.len"),
        (0x18000F07A, 0x530, "RakNetConnector::mServerIp"),
        (0x18000F349, 0x540, "RakNetConnector::mServerIp.len"),
        (0x18000F356, 0x530, "RakNetConnector::mServerIp"),
        (0x18000F411, 0x540, "RakNetConnector::mServerIp.len"),
        (0x18000F41E, 0x530, "RakNetConnector::mServerIp"),
        (0x18009D065, 0x428, "RakNetConnector::mPeer"),
        (0x1801D7497, 0x540, "RakNetConnector::mServerIp.len (Site 8)"),
        (0x1801D74B7, 0x594, "RakNetConnector::mPort (Site 8)"),
        (0x1801D74E3, 0x540, "RakNetConnector::mServerIp.len"),
        (0x18023F3FD, 0x540, "RakNetConnector::mServerIp.len (Site 9)"),
        (0x180254547, 0x540, "RakNetConnector::mServerIp.len (Site 10)"),
        (0x180255321, 0x540, "RakNetConnector::mServerIp.len (Site 11)"),
        (0x1801D74FD, 0x530, "RakNetConnector::mServerIp"),
        (0x18022ED77, 0x540, "RakNetConnector::mServerIp.len"),
        (0x18022ED81, 0x548, "RakNetConnector::mServerIp.cap"),
        (0x18022ED88, 0x528, "RakNetConnector::mJoinedIp.cap"),
        (0x18022ED92, 0x510, "RakNetConnector::mJoinedIp"),
        (0x18022ED99, 0x594, "RakNetConnector::mPort"),
        (0x18022EDA6, 0x530, "RakNetConnector::mServerIp"),
        (0x18022EE11, 0x510, "RakNetConnector::mJoinedIp"),
        (0x18022EE18, 0x594, "RakNetConnector::mPort"),
        (0x18022EE25, 0x530, "RakNetConnector::mServerIp"),
    ]:
        off = va_to_file_off(pe, insn_va)
        at, insn = find_number(md, buf[off:off + 15], insn_va)
        patch_bytes(
            buf, reloc_ranges, off + at,
            None,
            struct.pack("<i", number),
            f"{label} @ {hex(insn_va)} ({insn.mnemonic} {insn.op_str})",
            manifest["companion_offsets"],
        )

    # 6e2. Jesus:
    #   1) Build jesus_try_solid_liquid(BlockLegacy* rcx, BlockPos* rdx, const AABB* r8, vector<AABB>* r9)
    #      in the 393-byte NOP cave at 0x1800918b0..0x180091a39 (inside Sig #60's patched resolver):
    #      - Matches ALL liquids (8=flowing_water, 9=water, 10=flowing_lava, 11=lava) via [BlockLegacy+0x17e].
    #      - Active in BOTH Mode 0 (Legacy, default) and Mode 1 (Solid) so singleplayer internal server
    #        (which calls the same function) and client agree on solid water/lava collision.
    #      - Lock-free Shift/Sneak check (client keyMap @ 0x1803ba338, VK_SHIFT=0x10 / VK_LSHIFT=0xA0)
    #        so holding Shift lets the player dive and never races on UI InputHandler shared_ptr.
    #      - Anti-ceiling check via LocalPlayer AABBShapeComponent::min.y ([lp+0x250]+4 >= pos.y + 0.85f)
    #        so submerged players float smoothly up instead of getting trapped under water blocks.
    #      - Full 1.0-height solid AABB [(x,y,z),(x+1,y+1,z+1)] flush with shore blocks (fixes 0.7778 sinking),
    #        checks intersectTestBox (r8), pushes via unified MC heap, and returns 1 (true) so callers
    #        checking the boolean return value (e.g. BlockSource::vt+0x1c8) keep the box.
    #   2) Wire Hook [35] (0x18005dc7c..0x18005dd2c) to call 0x1800918b0; if it returns 1, set ebx=1 and
    #      jump to NoClip check (0x18005dde1) so NoClip still overrides and return value is 1 (true).
    #   3) Replace Jesus::onTick (0x180177484..0x1801774f2) fragile InputHandler+0x400 sneak check with
    #      lock-free keyMap[VK_SHIFT/VK_LSHIFT], and raise submerged buoyancy velocity (0.06f/0.11f -> 0.125f).
    jesus_cave_va = 0x1800918B0
    jc = bytearray()
    fixups = []  # (patch_offset_in_jc, target_label, kind)
    labels = {}

    def jc_rip_load(prefix: bytes, target_va: int, suffix: bytes = b""):
        jc.extend(prefix)
        next_va = jesus_cave_va + len(jc) + 4 + len(suffix)
        jc.extend(struct.pack("<i", target_va - next_va))
        jc.extend(suffix)

    def jc_jcc32(opcode2: bytes, label: str):
        jc.extend(opcode2)
        fixups.append((len(jc), label, "rel32"))
        jc.extend(b"\x00\x00\x00\x00")

    def jc_jmp32(label: str):
        jc.extend(b"\xE9")
        fixups.append((len(jc), label, "rel32"))
        jc.extend(b"\x00\x00\x00\x00")

    def jc_jcc8(opcode1: bytes, label: str):
        jc.extend(opcode1)
        fixups.append((len(jc), label, "rel8"))
        jc.extend(b"\x00")

    def jc_jmp8(label: str):
        jc.extend(b"\xEB")
        fixups.append((len(jc), label, "rel8"))
        jc.extend(b"\x00")

    # Prologue (5 pushes + sub rsp, 0x40 -> 16-byte aligned before calls)
    jc += b"\x53\x56\x57\x41\x54\x41\x57\x48\x83\xEC\x40"
    jc += b"\x48\x89\xCB"                      # mov rbx, rcx (BlockLegacy*)
    jc += b"\x48\x89\xD6"                      # mov rsi, rdx (BlockPos*)
    jc += b"\x4D\x89\xC4"                      # mov r12, r8  (intersectTestBox)
    jc += b"\x4D\x89\xCF"                      # mov r15, r9  (inoutBoxes)

    # Fast-path liquid ID filter: 8 <= mID <= 11 (flowing_water, water, flowing_lava, lava)
    jc += b"\x0F\xB7\x83\x7E\x01\x00\x00"      # movzx eax, word ptr [rbx + 0x17e]
    jc += b"\x83\xE8\x08"                      # sub eax, 8
    jc += b"\x83\xF8\x03"                      # cmp eax, 3
    jc_jcc32(b"\x0F\x87", "ret_zero")          # ja ret_zero

    # Check Jesus* != NULL and Jesus->isEnabled()
    jc_rip_load(b"\x48\x8B\x0D", 0x1803B8780)  # mov rcx, [Jesus*]
    jc += b"\x48\x85\xC9"                      # test rcx, rcx
    jc_jcc32(b"\x0F\x84", "ret_zero")          # je ret_zero
    jc += b"\x48\x8B\x01"                      # mov rax, [rcx]
    jc += b"\xFF\x90\xC8\x00\x00\x00"          # call qword ptr [rax + 0xc8]
    jc += b"\x84\xC0"                          # test al, al
    jc_jcc32(b"\x0F\x84", "ret_zero")          # je ret_zero

    # Lock-free Sneak check (VK_SHIFT=0x10 or VK_LSHIFT=0xA0 in keyMap @ 0x1803ba338)
    jc_rip_load(b"\x80\x3D", 0x1803BA338 + 0x10, b"\x00")
    jc_jcc32(b"\x0F\x85", "ret_zero")          # jne ret_zero
    jc_rip_load(b"\x80\x3D", 0x1803BA338 + 0xA0, b"\x00")
    jc_jcc32(b"\x0F\x85", "ret_zero")          # jne ret_zero

    # Convert BlockPos (x, y, z) to float (xmm0, xmm1, xmm2)
    jc += b"\xF3\x0F\x2A\x06"                  # cvtsi2ss xmm0, dword ptr [rsi]
    jc += b"\xF3\x0F\x2A\x4E\x04"              # cvtsi2ss xmm1, dword ptr [rsi + 4]
    jc += b"\xF3\x0F\x2A\x56\x08"              # cvtsi2ss xmm2, dword ptr [rsi + 8]

    # Submerged anti-ceiling check: require feetY >= pos.y + 0.85f
    jc_rip_load(b"\x48\x8B\x05", 0x1803BA1D8)  # mov rax, [GameData::localPlayer] (0x1803ba1d8; 0x1803ba1e0 is gameMode!)
    jc += b"\x48\x85\xC0"                      # test rax, rax
    jc_jcc8(b"\x74", "build_aabb")             # je build_aabb
    jc += b"\x48\x8B\x80\x50\x02\x00\x00"      # mov rax, [rax + 0x250] (AABBShapeComponent*)
    jc += b"\x48\x85\xC0"                      # test rax, rax
    jc_jcc8(b"\x74", "build_aabb")             # je build_aabb
    jc += b"\xF3\x0F\x10\x58\x04"              # movss xmm3, dword ptr [rax + 4] (min.y = feetY)
    jc += b"\xB8\x9A\x99\x59\x3F"              # mov eax, 0x3f59999a (0.85f)
    jc += b"\x66\x0F\x6E\xE0"                  # movd xmm4, eax
    jc += b"\xF3\x0F\x58\xE1"                  # addss xmm4, xmm1 (pos.y + 0.85f)
    jc += b"\x0F\x2E\xDC"                      # ucomiss xmm3, xmm4
    jc_jcc32(b"\x0F\x82", "ret_zero")          # jb ret_zero

    labels["build_aabb"] = len(jc)
    jc += b"\xB8\x00\x00\x80\x3F"              # mov eax, 0x3f800000 (1.0f)
    jc += b"\x66\x0F\x6E\xD8"                  # movd xmm3, eax
    jc += b"\xF3\x0F\x11\x44\x24\x20"          # movss [rsp + 0x20], xmm0 (min.x)
    jc += b"\xF3\x0F\x11\x4C\x24\x24"          # movss [rsp + 0x24], xmm1 (min.y)
    jc += b"\xF3\x0F\x11\x54\x24\x28"          # movss [rsp + 0x28], xmm2 (min.z)
    jc += b"\xF3\x0F\x58\xC3"                  # addss xmm0, xmm3 (max.x)
    jc += b"\xF3\x0F\x58\xCB"                  # addss xmm1, xmm3 (max.y)
    jc += b"\xF3\x0F\x58\xD3"                  # addss xmm2, xmm3 (max.z)
    jc += b"\xF3\x0F\x11\x44\x24\x2C"          # movss [rsp + 0x2c], xmm0 (max.x)
    jc += b"\xF3\x0F\x11\x4C\x24\x30"          # movss [rsp + 0x30], xmm1 (max.y)
    jc += b"\xF3\x0F\x11\x54\x24\x34"          # movss [rsp + 0x34], xmm2 (max.z)

    # intersectTestBox (r12) overlap check
    jc += b"\x4D\x85\xE4"                      # test r12, r12
    jc_jcc8(b"\x74", "push_box")               # je push_box
    jc += b"\xF3\x41\x0F\x10\x24\x24"          # movss xmm4, [r12]
    jc += b"\x0F\x2E\xE0"                      # ucomiss xmm4, xmm0
    jc_jcc8(b"\x73", "ret_zero")               # jae ret_zero
    jc += b"\xF3\x0F\x10\x64\x24\x20"          # movss xmm4, [rsp + 0x20]
    jc += b"\x41\x0F\x2E\x64\x24\x0C"          # ucomiss xmm4, [r12 + 0x0c]
    jc_jcc8(b"\x73", "ret_zero")               # jae ret_zero
    jc += b"\xF3\x41\x0F\x10\x64\x24\x04"      # movss xmm4, [r12 + 0x04]
    jc += b"\x0F\x2E\xE1"                      # ucomiss xmm4, xmm1
    jc_jcc8(b"\x73", "ret_zero")               # jae ret_zero
    jc += b"\xF3\x0F\x10\x64\x24\x24"          # movss xmm4, [rsp + 0x24]
    jc += b"\x41\x0F\x2E\x64\x24\x10"          # ucomiss xmm4, [r12 + 0x10]
    jc_jcc8(b"\x73", "ret_zero")               # jae ret_zero
    jc += b"\xF3\x41\x0F\x10\x64\x24\x08"      # movss xmm4, [r12 + 0x08]
    jc += b"\x0F\x2E\xE2"                      # ucomiss xmm4, xmm2
    jc_jcc8(b"\x73", "ret_zero")               # jae ret_zero
    jc += b"\xF3\x0F\x10\x64\x24\x28"          # movss xmm4, [rsp + 0x28]
    jc += b"\x41\x0F\x2E\x64\x24\x14"          # ucomiss xmm4, [r12 + 0x14]
    jc_jcc8(b"\x73", "ret_zero")               # jae ret_zero

    labels["push_box"] = len(jc)
    jc += b"\x49\x8B\x57\x08"                  # mov rdx, [r15 + 8]
    jc += b"\x49\x3B\x57\x10"                  # cmp rdx, [r15 + 0x10]
    jc_jcc8(b"\x74", "reallocate")             # je reallocate
    jc += b"\x0F\x10\x44\x24\x20"              # movups xmm0, [rsp + 0x20]
    jc += b"\x0F\x11\x02"                      # movups [rdx], xmm0
    jc += b"\x48\x8B\x44\x24\x30"              # mov rax, [rsp + 0x30]
    jc += b"\x48\x89\x42\x10"                  # mov [rdx + 0x10], rax
    jc += b"\x49\x83\x47\x08\x18"              # add qword ptr [r15 + 8], 0x18
    jc_jmp8("ret_one")

    labels["reallocate"] = len(jc)
    jc += b"\x4C\x89\xF9"                      # mov rcx, r15 (rdx already == end)
    jc += b"\x4C\x8D\x44\x24\x20"              # lea r8, [rsp + 0x20]
    jc += b"\xE8" + struct.pack("<i", 0x18007BE00 - (jesus_cave_va + len(jc) + 5))

    labels["ret_one"] = len(jc)
    jc += b"\xB8\x01\x00\x00\x00"              # mov eax, 1
    jc_jmp8("epilogue")

    labels["ret_zero"] = len(jc)
    jc += b"\x31\xC0"                          # xor eax, eax

    labels["epilogue"] = len(jc)
    jc += b"\x48\x83\xC4\x40\x41\x5F\x41\x5C\x5F\x5E\x5B\xC3"

    for foff, lbl, kind in fixups:
        tgt = labels[lbl]
        if kind == "rel32":
            struct.pack_into("<i", jc, foff, tgt - (foff + 4))
        elif kind == "rel8":
            rel = tgt - (foff + 1)
            assert -128 <= rel <= 127, f"rel8 overflow for {lbl}: {rel}"
            struct.pack_into("<b", jc, foff, rel)

    assert len(jc) <= (0x180091A39 - jesus_cave_va), f"Jesus helper too large: {len(jc)} bytes"
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, jesus_cave_va),
        b"\x90" * len(jc), bytes(jc),
        f"Jesus solid-liquid collision helper ({len(jc)}B) @ {hex(jesus_cave_va)}",
        manifest["null_safety_guards"],
    )

    # Wire Hook [35] (0x18005dc7c..0x18005dd2c, 176 bytes) -> jesus_try_solid_liquid
    h35_va, h35_end = 0x18005DC7C, 0x18005DD2C
    h35_code = bytearray()
    h35_code += b"\x4C\x89\xF1"                # mov rcx, r14 (BlockLegacy*)
    h35_code += b"\x48\x89\xF2"                # mov rdx, rsi (BlockPos*)
    h35_code += b"\x4C\x8B\x45\x70"            # mov r8, [rbp + 0x70] (intersectTestBox)
    h35_code += b"\x4D\x89\xF9"                # mov r9, r15 (inoutBoxes)
    h35_code += b"\xE8" + struct.pack("<i", jesus_cave_va - (h35_va + len(h35_code) + 5))
    h35_code += b"\x84\xC0"                    # test al, al
    h35_code += b"\x74\x0A"                    # je +10 (fall through to NOPs -> 0x18005dd2c)
    h35_code += b"\xBB\x01\x00\x00\x00"        # mov ebx, 1
    h35_code += b"\xE9" + struct.pack("<i", 0x18005DDE1 - (h35_va + len(h35_code) + 5))
    assert len(h35_code) <= (h35_end - h35_va)
    h35_code += b"\x90" * ((h35_end - h35_va) - len(h35_code))
    h35_off = va_to_file_off(pe, h35_va)
    patch_bytes(
        buf, reloc_ranges, h35_off,
        bytes(buf[h35_off:h35_off + len(h35_code)]), bytes(h35_code),
        "Hook [35] Jesus liquid collision dispatch (both Legacy & Solid, all water/lava IDs 8..11) @ 0x18005dc7c",
        manifest["null_safety_guards"],
    )

    # Replace Jesus::onTick sneak check (0x180177484..0x1801774f2, 110 bytes) with lock-free keyMap[VK_SHIFT/LSHIFT]
    jt_va, jt_end = 0x180177484, 0x1801774F2
    jt_code = bytearray()
    jt_code += b"\x80\x3D" + struct.pack("<i", (0x1803BA338 + 0x10) - (jt_va + len(jt_code) + 7)) + b"\x00"
    jt_code += b"\x0F\x85" + struct.pack("<i", 0x1801777AC - (jt_va + len(jt_code) + 6))
    jt_code += b"\x80\x3D" + struct.pack("<i", (0x1803BA338 + 0xA0) - (jt_va + len(jt_code) + 7)) + b"\x00"
    jt_code += b"\x0F\x85" + struct.pack("<i", 0x1801777AC - (jt_va + len(jt_code) + 6))
    assert len(jt_code) <= (jt_end - jt_va)
    jt_code += b"\x90" * ((jt_end - jt_va) - len(jt_code))
    jt_off = va_to_file_off(pe, jt_va)
    patch_bytes(
        buf, reloc_ranges, jt_off,
        bytes(buf[jt_off:jt_off + len(jt_code)]), bytes(jt_code),
        "Jesus::onTick sneak check -> lock-free keyMap[VK_SHIFT/VK_LSHIFT] @ 0x180177484",
        manifest["null_safety_guards"],
    )

    # Raise submerged buoyancy in Jesus::onTick (Mode 0: 0.06f -> 0.125f, Mode 1: 0.11f -> 0.125f)
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x1801775C6),
        None,
        bytes.fromhex("c7401c0000003e"),
        "Jesus::onTick Mode 0 submerged buoyancy 0.06f -> 0.125f @ 0x1801775c6",
        manifest["null_safety_guards"],
    )
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x180177737),
        None,
        bytes.fromhex("c7401c0000003e"),
        "Jesus::onTick Mode 1 submerged buoyancy 0.11f -> 0.125f @ 0x180177737",
        manifest["null_safety_guards"],
    )

    # 6f. Append .hbext section (Hitbox Bow & Crossbow + Singleplayer Fly Sync + ClickGUI In-Menu Keybinds)
    hbext_bin_path = os.path.join(WORKSPACE, "hitbox_bow_ext_26_71.bin")
    with open(hbext_bin_path, "rb") as f:
        hbext_raw = f.read()
    HBEXT_VA = 0x41C000
    HBEXT_SIZE = 0xC000
    assert len(hbext_raw) <= HBEXT_SIZE, f"hitbox_bow_ext_26_71.bin too large: {len(hbext_raw)}"
    hbext_padded = hbext_raw + b"\x00" * (HBEXT_SIZE - len(hbext_raw))

    # 6g. Sig #9 / BlockESP: its cached mesh must be built, drawn and destroyed by the game.
    #     The client's own Tessellator::end writes another Mesh layout than 26.71 has,
    #     so BlockESP's end and destroy calls go to the two thunks below. Nothing else is redirected.
    MESH_END_OFF, MESH_FREE_OFF = 0xBF00, 0xBF80
    assert len(hbext_raw) <= MESH_END_OFF, "hbext payload now overlaps the mesh thunks"

    def lea_rax_game(rva: int) -> bytes:  # lea rax, [rbx + rva]
        return b"\x48\x8D\x83" + struct.pack("<i", rva)

    # rcx = Tessellator*, rdx = Mesh* out; same calls as the game's renderMeshImmediately
    mesh_end = (
        b"\x56\x57\x53\x48\x83\xEC\x40"                  # push rsi/rdi/rbx; sub rsp, 0x40
        b"\x48\x89\xCE\x48\x89\xD7"                        # mov rsi, rcx; mov rdi, rdx
        b"\x65\x48\x8B\x04\x25\x60\x00\x00\x00"          # mov rax, gs:[0x60]
        b"\x48\x8B\x58\x10"                                # mov rbx, [rax+0x10] (game base)
        + lea_rax_game(0x05E1A1D0) + b"\xFF\xD0"             # call supplementary-field query
        + b"\x66\x89\x44\x24\x20"                           # mov [rsp+0x20], ax
        + lea_rax_game(0x10813DD4)                           # "RenderMeshImmediately"
        + b"\x48\x89\x44\x24\x28"                           # mov [rsp+0x28], rax
        b"\x48\xC7\x44\x24\x30\x15\x00\x00\x00"           # mov qword [rsp+0x30], 21
        b"\x48\x89\xF1\x48\x89\xFA"                        # mov rcx, rsi; mov rdx, rdi
        b"\x45\x31\xC0"                                      # xor r8d, r8d (keep the mesh, mode 0)
        b"\x4C\x8D\x4C\x24\x28"                              # lea r9, [rsp+0x28]
        + lea_rax_game(0x02238370) + b"\xFF\xD0"             # call Tessellator::end
        + b"\x48\x83\xC4\x40\x5B\x5F\x5E\xC3"                # add rsp, 0x40; pop; ret
    )
    mesh_free = build_mc_tail_jmp(0x04B64A00)                # Mesh::~Mesh
    hbext_padded = bytearray(hbext_padded)
    hbext_padded[MESH_END_OFF:MESH_END_OFF + len(mesh_end)] = mesh_end
    hbext_padded[MESH_FREE_OFF:MESH_FREE_OFF + len(mesh_free)] = mesh_free

    for site_va, opcode, old_target, thunk_off, label in (
        (0x18012EBEA, b"\xE8", 0x18002EDE0, MESH_END_OFF, "BlockESP Tessellator::end -> game thunk"),
        (0x18013BEB4, b"\xE9", 0x180025050, MESH_FREE_OFF, "BlockESP cached Mesh destroy -> game ~Mesh thunk"),
    ):
        patch_bytes(
            buf, reloc_ranges, va_to_file_off(pe, site_va),
            opcode + struct.pack("<i", old_target - (site_va + 5)),
            opcode + struct.pack("<i", B_BASE + HBEXT_VA + thunk_off - (site_va + 5)),
            f"{label} @ {hex(site_va)}", manifest["null_safety_guards"],
        )

    # Mesh::renderMesh moved two "is set" flags (now +0x30 and +0x18); clear both
    # argument structs along with the texture array (memset length 0x1b8).
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x1800258E9),
        None, bytes.fromhex("41b8b8010000"),
        "Untextured renderMesh wrapper: zero optional arguments @ 0x1800258e9",
        manifest["null_safety_guards"],
    )

    # 6h. AirJump / AirSwim for 26.71 and Hitbox's blocked-target rule (yorune_fix_26_71.c, build_fix.sh)
    FIX_OFF = 0xAD00
    with open(os.path.join(WORKSPACE, "yorune_fix_26_71.bin"), "rb") as f:
        fix_blob = f.read()
    assert len(hbext_raw) <= FIX_OFF and FIX_OFF + len(fix_blob) <= MESH_END_OFF, "fix blob does not fit"
    hbext_padded[FIX_OFF:FIX_OFF + len(fix_blob)] = fix_blob
    fix_va = B_BASE + HBEXT_VA + FIX_OFF

    # bow aim assist: "add rax, isValidTarget; call rax" -> call the version that also refuses blocked targets
    # found by its bytes, since the blob is rebuilt when it changes: mov rax,[rbx]; movzx edx,[rbx+0x38]; mov rcx,rsi
    lead = bytes.fromhex("488b030fb653384889f1")
    assert hbext_raw.count(lead + bytes.fromhex("480560120000ffd0")) == 1, "bow target test not found"
    bow_off = hbext_raw.index(lead + bytes.fromhex("480560120000ffd0")) + len(lead)
    bow_va = B_BASE + HBEXT_VA + bow_off
    hbext_padded[bow_off:bow_off + 8] = (
        b"\xE8" + struct.pack("<i", fix_va + 0x18 - (bow_va + 5)) + b"\x90\x90\x90")

    # Several games at once: the client must hook its own window, not the first one called "Minecraft"
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x1800AF74C),
        b"\xFF\x15" + struct.pack("<i", 0x18033A128 - 0x1800AF752),                 # call [FindWindowW]
        b"\xE8" + struct.pack("<i", (fix_va + 0x28) - 0x1800AF751) + b"\x90",     # call own_window
        "Window hook: find this game's own window @ 0x1800af74c",
        manifest["null_safety_guards"],
    )

    # Wire ClickGUI In-Menu Keybind hooks into .hbext entry table (+0x20..+0x40):
    #   1) 0x180013720 (ClickGUI::onMouseClickUpdate): jmp kb_on_mouse_click (+0x20)
    kb_mc_va = 0x180013720
    kb_mc_off = va_to_file_off(pe, kb_mc_va)
    kb_mc_new = b"\xE9" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x20) - (kb_mc_va + 5)) + b"\x90\x90\x90"
    patch_bytes(
        buf, reloc_ranges, kb_mc_off,
        bytes(buf[kb_mc_off:kb_mc_off + 8]), kb_mc_new,
        "ClickGUI::onMouseClickUpdate -> kb_on_mouse_click (adds middle-click tracking) @ 0x180013720",
        manifest["null_safety_guards"],
    )

    #   2) 0x1801f1e47 (ClickGUI::render end flush): call kb_post_render_flush (+0x28)
    kb_fl_va = 0x1801F1E47
    kb_fl_off = va_to_file_off(pe, kb_fl_va)
    kb_fl_old = b"\xE8" + struct.pack("<i", 0x18000BF10 - (kb_fl_va + 5))
    kb_fl_new = b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x28) - (kb_fl_va + 5))
    patch_bytes(
        buf, reloc_ranges, kb_fl_off,
        kb_fl_old, kb_fl_new,
        "ClickGUI::render flush -> kb_post_render_flush @ 0x1801f1e47",
        manifest["null_safety_guards"],
    )

    #   3) 0x1801ed54b (ClickGUI::renderCategory mod name drawText): call kb_mod_row_tramp (+0x30)
    kb_mr_va = 0x1801ED54B
    kb_mr_off = va_to_file_off(pe, kb_mr_va)
    kb_mr_old = b"\xE8" + struct.pack("<i", 0x18000C1B0 - (kb_mr_va + 5))
    kb_mr_new = b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x30) - (kb_mr_va + 5))
    patch_bytes(
        buf, reloc_ranges, kb_mr_off,
        kb_mr_old, kb_mr_new,
        "ClickGUI::renderCategory mod row -> kb_mod_row_tramp (badge + middle-click bind) @ 0x1801ed54b",
        manifest["null_safety_guards"],
    )

    #   4) 0x1801ed560 (ClickGUI::renderCategory settings->size() > 2 guard): allow expanding ALL modules
    kb_ex_off = va_to_file_off(pe, 0x1801ED560)
    patch_bytes(
        buf, reloc_ranges, kb_ex_off,
        b"\x72\x4E", b"\x90\x90",
        "ClickGUI::renderCategory allow expanding all modules (for Keybind setting) @ 0x1801ed560",
        manifest["null_safety_guards"],
    )

    #   5) 0x1801ef2bc (ClickGUI::renderCategory end of settings loop): call kb_settings_row_tramp (+0x38)
    kb_sr_va = 0x1801EF2BC
    kb_sr_off = va_to_file_off(pe, kb_sr_va)
    kb_sr_old = bytes.fromhex("f30f10055c9b1e00")
    kb_sr_new = b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x38) - (kb_sr_va + 5)) + b"\x90\x90\x90"
    patch_bytes(
        buf, reloc_ranges, kb_sr_off,
        kb_sr_old, kb_sr_new,
        "ClickGUI::renderCategory settings end -> kb_settings_row_tramp ('Keybind: <KEY>') @ 0x1801ef2bc",
        manifest["null_safety_guards"],
    )

    #   6) 0x1800afa78..0x1800afa9f (KeyHook keydown dispatch): intercept before module/ClickGUI handlers
    kb_kh_va, kb_kh_end = 0x1800AFA78, 0x1800AFA9F
    kb_kh_code = bytearray()
    kb_kh_code += b"\x89\xE9"                  # mov ecx, ebp (vk)
    kb_kh_code += b"\x48\x8D\x54\x24\x2E"      # lea rdx, [rsp + 0x2e] (bool* cancel)
    kb_kh_code += b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x40) - (kb_kh_va + len(kb_kh_code) + 5))
    kb_kh_code += b"\x84\xC0"                  # test al, al
    rel8_skip = 0x1800AFAB6 - (kb_kh_va + len(kb_kh_code) + 2)
    assert -128 <= rel8_skip <= 127
    kb_kh_code += b"\x75" + struct.pack("<b", rel8_skip)  # jne 0x1800afab6 (skip module & ClickGUI handlers)
    assert len(kb_kh_code) <= (kb_kh_end - kb_kh_va)
    kb_kh_code += b"\x90" * ((kb_kh_end - kb_kh_va) - len(kb_kh_code))
    kb_kh_off = va_to_file_off(pe, kb_kh_va)
    patch_bytes(
        buf, reloc_ranges, kb_kh_off,
        bytes(buf[kb_kh_off:kb_kh_off + len(kb_kh_code)]), bytes(kb_kh_code),
        "KeyHook keydown -> kb_keyhook_keydown (ClickGUI keybind capture) @ 0x1800afa78",
        manifest["null_safety_guards"],
    )

    #   7) 0x18004d250 (CameraHelper): jmp freecam_get_camera_comp (+0x48; fixes 9880.dmp Freecam crash:
    #      CI::mMinecraft +0x1E0, Minecraft::mEntityRegistry +0x130, 0x4F6047C7 stride 0x128, pos +0x48..+0x50)
    fc_va = 0x18004D250
    fc_off = va_to_file_off(pe, fc_va)
    fc_new = b"\xE9" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x48) - (fc_va + 5))
    patch_bytes(
        buf, reloc_ranges, fc_off,
        bytes(buf[fc_off:fc_off + 5]), fc_new,
        "CameraHelper -> freecam_get_camera_comp (Freecam fix) @ 0x18004d250",
        manifest["null_safety_guards"],
    )

    #   8) 0x1800a7fe0 (Hook [1] onLevelRender): call freecam_update_dt_and_level_render (+0x50;
    #      keeps GameData::deltaTime @ 0x1803ba31c updated every frame since Hook [36] sig#61 was missed)
    dt_va = 0x1800A7FE0
    dt_off = va_to_file_off(pe, dt_va)
    dt_old = b"\xE8" + struct.pack("<i", 0x18020CA30 - (dt_va + 5))
    dt_new = b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x50) - (dt_va + 5))
    patch_bytes(
        buf, reloc_ranges, dt_off,
        dt_old, dt_new,
        "Hook [1] onLevelRender -> freecam_update_dt_and_level_render (updates deltaTime) @ 0x1800a7fe0",
        manifest["null_safety_guards"],
    )

    #   9) 0x1800ad763..0x1800ad773 (Hook [48] RenderChunkGeometry::updateVisibility):
    #      call freecam_hook48_should_uncull (+0x70) so BOTH Xray and Freecam disable subchunk cave culling
    h48_va = 0x1800AD763
    h48_off = va_to_file_off(pe, h48_va)
    h48_new = b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x70) - (h48_va + 5)) + b"\x90" * 11
    patch_bytes(
        buf, reloc_ranges, h48_off,
        bytes(buf[h48_off:h48_off + 16]), h48_new,
        "Hook [48] visibility check -> freecam_hook48_should_uncull (Xray || Freecam) @ 0x1800ad763",
        manifest["null_safety_guards"],
    )

    #  10) 0x1801ec773 (ModuleManager::initModules last registerModule call):
    #      call automace_register (+0x80) which runs original 0x18020b2a0 and registers native AutoMace (Combat)
    am_va = 0x1801EC773
    am_off = va_to_file_off(pe, am_va)
    am_old = b"\xE8" + struct.pack("<i", 0x18020B2A0 - (am_va + 5))
    am_new = b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x80) - (am_va + 5))
    patch_bytes(
        buf, reloc_ranges, am_off,
        am_old, am_new,
        "ModuleManager::initModules tail -> automace_register (native Combat AutoMace) @ 0x1801ec773",
        manifest["null_safety_guards"],
    )

    #  11) 0x1800a17a0 (Hook [56] Hitbox::expandAll call):
    #      call hitbox_expand_smart (+0x88) so holding blocks/placeables temporarily restores vanilla hitboxes
    #      and lets you build right around mobs/players while Hitbox stays enabled.
    #      It now goes through hitbox_checked (fix blob +0x10), which calls +0x88 and then
    #      puts targets behind blocks or in cobweb back to their real size.
    hb_va = 0x1800A17A0
    hb_off = va_to_file_off(pe, hb_va)
    hb_old = b"\xE8" + struct.pack("<i", 0x1801C4AC0 - (hb_va + 5))
    hb_new = b"\xE8" + struct.pack("<i", (fix_va + 0x10) - (hb_va + 5))
    patch_bytes(
        buf, reloc_ranges, hb_off,
        hb_old, hb_new,
        "Hook [56] Hitbox::expandAll -> hitbox_expand_smart (build-safe Hitbox) @ 0x1800a17a0",
        manifest["null_safety_guards"],
    )

    assert pe.FILE_HEADER.NumberOfSections == 9
    assert pe.OPTIONAL_HEADER.SizeOfImage == HBEXT_VA
    file_align = pe.OPTIONAL_HEADER.FileAlignment
    assert len(buf) % file_align == 0
    hbext_raw_off = len(buf)

    ext_vtable_hooks = [
        (0x180306510, 0x18018F770, B_BASE + HBEXT_VA + 0xAD00, "AirJump::vtable+0x40 (onTick -> airjump_on_tick)"),
        (0x180305340, 0x18017BC40, B_BASE + HBEXT_VA + 0xAD08, "AirSwim::vtable+0x40 (onTick -> airswim_on_tick)"),
        (0x1803187A8, 0x180015BB0, B_BASE + HBEXT_VA + 0x00, "Hitbox::vtable+0xd8 (onSendPacket -> hitbox_on_send_packet)"),
        (0x1803048C0, 0x1801723C0, B_BASE + HBEXT_VA + 0x08, "Fly::vtable+0x40 (onTick -> fly_sp_on_tick)"),
        (0x1803048D8, 0x1801721B0, B_BASE + HBEXT_VA + 0x10, "Fly::vtable+0x58 (onEnable -> fly_sp_on_enable)"),
        (0x1803048E0, 0x180173360, B_BASE + HBEXT_VA + 0x18, "Fly::vtable+0x60 (onDisable -> fly_sp_on_disable)"),
        (0x180306AB8, 0x18019BD70, B_BASE + HBEXT_VA + 0x58, "Freecam::vtable+0x58 (onEnable -> freecam_on_enable)"),
        (0x180306AA0, 0x180015BB0, B_BASE + HBEXT_VA + 0x60, "Freecam::vtable+0x40 (onTick -> freecam_on_tick)"),
        (0x180306AE0, 0x18019C9A0, B_BASE + HBEXT_VA + 0x78, "Freecam::vtable+0x80 (onLevelRender -> freecam_on_level_render)"),
        (0x180306AE8, 0x18019CC90, B_BASE + HBEXT_VA + 0x68, "Freecam::vtable+0x88 (onMove -> freecam_on_move)"),
    ]
    dir64_relocs = {
        e.rva
        for blk in pe.DIRECTORY_ENTRY_BASERELOC
        for e in blk.entries
        if e.type == 10
    }
    hooked_vt_manifest = []
    for vt_slot_va, expected_old, new_ptr, desc in ext_vtable_hooks:
        slot_rva = vt_slot_va - B_BASE
        assert slot_rva in dir64_relocs, f"Missing DIR64 relocation at {hex(vt_slot_va)} ({desc})"
        slot_off = va_to_file_off(pe, vt_slot_va)
        old_val = struct.unpack_from("<Q", buf, slot_off)[0]
        assert old_val == expected_old, f"Unexpected {desc} value: {hex(old_val)} != {hex(expected_old)}"
        struct.pack_into("<Q", buf, slot_off, new_ptr)
        hooked_vt_manifest.append({
            "vtable_slot_va": hex(vt_slot_va),
            "old_handler_va": hex(old_val),
            "new_handler_va": hex(new_ptr),
            "label": desc,
        })

    new_sec_hdr_off = pe.sections[-1].get_file_offset() + 40
    assert bytes(buf[new_sec_hdr_off:new_sec_hdr_off + 40]) == b"\x00" * 40, "Section header slot not empty"
    sec_hdr = struct.pack(
        "<8sIIIIIIHHI",
        b".hbext\x00\x00",
        HBEXT_SIZE,
        HBEXT_VA,
        HBEXT_SIZE,
        hbext_raw_off,
        0, 0, 0, 0,
        0xE0000020,
    )
    buf[new_sec_hdr_off:new_sec_hdr_off + 40] = sec_hdr

    num_sec_off = pe.FILE_HEADER.get_file_offset() + 2
    assert struct.unpack_from("<H", buf, num_sec_off)[0] == 9
    struct.pack_into("<H", buf, num_sec_off, 10)
    size_img_off = pe.OPTIONAL_HEADER.get_file_offset() + 56
    assert struct.unpack_from("<I", buf, size_img_off)[0] == HBEXT_VA
    struct.pack_into("<I", buf, size_img_off, HBEXT_VA + HBEXT_SIZE)

    buf.extend(hbext_padded)
    manifest["hitbox_bow_extension"] = {
        "section_name": ".hbext",
        "virtual_address": hex(HBEXT_VA),
        "virtual_size": hex(HBEXT_SIZE),
        "raw_offset": hex(hbext_raw_off),
        "payload_bytes": len(hbext_raw),
        "vtable_hooks": hooked_vt_manifest,
    }

    # 6g. Append .cgui section (Selectable Customizable Sidebar ClickGUI)
    cgui_bin_path = os.path.join(WORKSPACE, "clickgui_sidebar_26_71.bin")
    with open(cgui_bin_path, "rb") as f:
        cgui_raw = f.read()
    assert OLD_NAME.upper() not in cgui_raw.upper(), "menu blob is out of date, run build_menu.sh"
    CGUI_VA = HBEXT_VA + HBEXT_SIZE  # 0x428000
    CGUI_SIZE = 0x178000              # the Seed tab at 0xA8000, the menu, the extra modules at 0x34000, signposts to the bots at 0x40000, your own modules at 0x60000, drawings for the menu at 0x70000 and the bots at 0xC8000 (the build scripts check that they do not meet)
    assert len(cgui_raw) <= CGUI_SIZE, f"clickgui_sidebar_26_71.bin too large: {len(cgui_raw)}"
    cgui_padded = bytearray(cgui_raw + b"\x00" * (CGUI_SIZE - len(cgui_raw)))

    # 6g-1. AutoTool ... LowHealth, and the PvP modules Criticals ... TargetHUD (yorune_extras_26_71.c, build_extras.sh)
    EXTRAS_OFF = 0x34000
    with open(os.path.join(WORKSPACE, "yorune_extras_26_71.bin"), "rb") as f:
        extras = f.read()
    assert len(cgui_raw) < EXTRAS_OFF, "menu blob now reaches the extra modules"
    assert EXTRAS_OFF + len(extras) <= CGUI_SIZE, "extra modules do not fit"
    cgui_padded[EXTRAS_OFF:EXTRAS_OFF + len(extras)] = extras
    # BaseFinder and XrayBot (yorune_bots_26_71.c, build_bots.sh)
    SEED_OFF = 0xA8000
    BOTS_OFF, BOTS_SIGNS = 0xC8000, 0x40000                                 # the bots outgrew their old place: what calls them there is sent on
    with open(os.path.join(WORKSPACE, "yorune_bots_26_71.bin"), "rb") as f:
        bots = f.read()
    OWN_OFF = 0x60000
    assert EXTRAS_OFF + len(extras) <= BOTS_SIGNS and BOTS_OFF + len(bots) <= CGUI_SIZE, "the bots do not fit"
    for entry in (0, 8, 0x10):
        cgui_padded[BOTS_SIGNS + entry:BOTS_SIGNS + entry + 5] = b"\xE9" + struct.pack("<i", BOTS_OFF - BOTS_SIGNS - 5)
    cgui_padded[BOTS_OFF:BOTS_OFF + len(bots)] = bots
    # the modules you write yourself in the launcher (yorune_own_26_71.c, build_own.sh)
    with open(os.path.join(WORKSPACE, "yorune_own_26_71.bin"), "rb") as f:
        own = f.read()
    ART_OFF = 0x70000
    assert OWN_OFF + len(own) <= ART_OFF, "your own modules do not fit"
    with open(os.path.join(WORKSPACE, "clickgui_sidebar_26_71_art.bin"), "rb") as f:
        art = f.read()
    assert ART_OFF + len(art) <= SEED_OFF, "the drawings do not fit"
    cgui_padded[ART_OFF:ART_OFF + len(art)] = art
    # the menu's Seed tab, and its words in all languages (seedmenu_26_71.h, build_menu.sh)
    with open(os.path.join(WORKSPACE, "clickgui_sidebar_26_71_seed.bin"), "rb") as f:
        seed = f.read()
    assert SEED_OFF + len(seed) <= BOTS_OFF, "the Seed tab does not fit"
    cgui_padded[SEED_OFF:SEED_OFF + len(seed)] = seed
    cgui_padded[OWN_OFF:OWN_OFF + len(own)] = own
    reg_va = 0x1801EC773
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, reg_va),
        b"\xE8" + struct.pack("<i", (B_BASE + HBEXT_VA + 0x80) - (reg_va + 5)),
        b"\xE8" + struct.pack("<i", (B_BASE + CGUI_VA + OWN_OFF) - (reg_va + 5)),
        "ModuleManager::initModules tail -> own_register (which first runs bots_register, extras_register and automace_register) @ 0x1801ec773",
        manifest["null_safety_guards"],
    )

    # LocalPlayer::applyTurnDelta is gone from the game: Aimbot, BowAimbot and AntiAFK turn the camera itself (cameraturn_26_71.h)
    turn_va = 0x18007A9F0
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, turn_va),
        bytes.fromhex("5556574883ec30"),
        b"\xE9" + struct.pack("<i", (B_BASE + CGUI_VA + BOTS_OFF + 8) - (turn_va + 5)) + b"\x90" * 2,
        "LocalPlayer::applyTurnDelta -> turn_camera @ 0x18007a9f0",
        manifest["null_safety_guards"],
    )

    # The client's own lists in the game's entity registry outlive the client: take them over when it is loaded again.
    for site, entry, name in ((0x1800996A0, 0x98, "first"), (0x1801CA900, 0xA0, "Hitbox")):
        patch_bytes(
            buf, reloc_ranges, va_to_file_off(pe, site),
            bytes.fromhex("488b4010e90b010000"),
            b"\xE9" + struct.pack("<i", B_BASE + CGUI_VA + entry - (site + 5)) + b"\x90" * 4,
            f"entity list found ({name}) -> adopt_storage @ {hex(site)}",
            manifest["null_safety_guards"],
        )

    # Its own wait "while the game is loading" has no end, and on some servers the game never stops saying so: cgui_wait_for_game does it
    patch_bytes(
        buf, reloc_ranges, va_to_file_off(pe, 0x1801EA75F),
        bytes.fromhex("7409"), bytes.fromhex("eb09"),
        "start-up: wait while loading -> cgui_wait_for_game did that @ 0x1801ea75f",
        manifest["null_safety_guards"],
    )

    # Wire 5 surgical call-site hooks into .cgui entry table (+0x00..+0x20):
    cgui_call_hooks = [
        (0x180053184, 0x1801F18A0, B_BASE + CGUI_VA + 0x00, "ClickGui::render call -> cgui_render_dispatch"),
        (0x1800AFD17, 0x180013720, B_BASE + CGUI_VA + 0x08, "ClickGui::onMouseClickUpdate call -> cgui_on_mouse_click"),
        (0x1800AFD96, 0x1801F23F0, B_BASE + CGUI_VA + 0x10, "ClickGui::onWheelScroll call -> cgui_on_wheel_scroll"),
        (0x1800AFA7F, B_BASE + HBEXT_VA + 0x40, B_BASE + CGUI_VA + 0x18, "KeyHook keydown call -> cgui_keyhook_keydown"),
        (0x1800AFAB1, 0x1801F2400, B_BASE + CGUI_VA + 0x20, "ClickGui::onKeyUpdate call -> cgui_on_key_update"),
        (0x1801EA735, 0x18009E7C0, B_BASE + CGUI_VA + 0x28, "start-up GameData::init call -> cgui_wait_for_game (retry instead of unloading)"),
    ]
    cgui_hooks_manifest = []
    for site_va, exp_tgt, new_tgt, desc in cgui_call_hooks:
        site_off = va_to_file_off(pe, site_va)
        old_bytes = b"\xE8" + struct.pack("<i", exp_tgt - (site_va + 5))
        new_bytes = b"\xE8" + struct.pack("<i", new_tgt - (site_va + 5))
        patch_bytes(
            buf, reloc_ranges, site_off,
            old_bytes, new_bytes,
            f"{desc} @ {hex(site_va)}",
            manifest["null_safety_guards"],
        )
        cgui_hooks_manifest.append({
            "call_site_va": hex(site_va),
            "old_target_va": hex(exp_tgt),
            "new_target_va": hex(new_tgt),
            "label": desc,
        })

    assert len(buf) % file_align == 0
    cgui_raw_off = len(buf)
    cgui_sec_hdr_off = new_sec_hdr_off + 40
    assert bytes(buf[cgui_sec_hdr_off:cgui_sec_hdr_off + 40]) == b"\x00" * 40, "Section header slot 11 not empty"
    cgui_sec_hdr = struct.pack(
        "<8sIIIIIIHHI",
        b".cgui\x00\x00\x00",
        CGUI_SIZE,
        CGUI_VA,
        CGUI_SIZE,
        cgui_raw_off,
        0, 0, 0, 0,
        0xE0000020,
    )
    buf[cgui_sec_hdr_off:cgui_sec_hdr_off + 40] = cgui_sec_hdr
    struct.pack_into("<H", buf, num_sec_off, 11)
    struct.pack_into("<I", buf, size_img_off, CGUI_VA + CGUI_SIZE)
    buf.extend(cgui_padded)
    manifest["sidebar_clickgui_extension"] = {
        "section_name": ".cgui",
        "virtual_address": hex(CGUI_VA),
        "virtual_size": hex(CGUI_SIZE),
        "raw_offset": hex(cgui_raw_off),
        "payload_bytes": len(cgui_raw),
        "call_hooks": cgui_hooks_manifest,
    }

    # 6g-2. HUD in the ink style. Each hook hands back to the client's own code for other looks.
    CGUI = B_BASE + CGUI_VA
    hud_hooks = []

    def hud_patch(va, old, new, what):
        o = va_to_file_off(pe, va)
        assert bytes(buf[o:o + len(old)]) == old and len(old) == len(new), f"{what}: unexpected bytes at {hex(va)}"
        buf[o:o + len(new)] = new
        hud_hooks.append({"va": hex(va), "what": what, "old": old.hex(), "new": new.hex()})

    # The Arraylist module's draw slot is a relocated pointer, so writing another one keeps working with ASLR.
    hud_patch(0x180301DD8, struct.pack("<Q", 0x180142AC0), struct.pack("<Q", CGUI + 0x30), "Arraylist draw -> cgui_module_list")
    # The menu module does nothing in its tick: the Items tab gives and enchants there.
    hud_patch(0x180319CB0, struct.pack("<Q", 0x180015BB0), struct.pack("<Q", CGUI + 0x88), "ClickGui tick -> cgui_items_tick")
    for va, entry, what in [
        (0x1800543B6, 0x38, "pop-up loop -> cgui_popups_tramp"),
        (0x1800531A6, 0x40, "watermark block -> cgui_watermark_tramp"),
    ]:
        o = va_to_file_off(pe, va)
        old = bytes(buf[o:o + 14])     # mov rax, [clientInstance] / mov rax, [rax+0x678]; the trampoline repeats both
        assert old[:3] == b"\x48\x8b\x05" and old[7:] == bytes.fromhex("488b8078060000"), f"{what}: unexpected code"
        assert va + 7 + struct.unpack_from("<i", old, 3)[0] == 0x1803BA1D0, what
        check_no_reloc_overlap(reloc_ranges, o, 14, what)
        hud_patch(va, old, b"\xe9" + struct.pack("<i", CGUI + entry - (va + 5)) + b"\x90" * 9, what)
    # Title screen: draw our scene under the game's menu, restyle its buttons, then draw the Yorune client panel on top.
    hud_patch(0x180052685, b"\xe8" + struct.pack("<i", 0x18000B3B0 - 0x18005268A),
              b"\xe8" + struct.pack("<i", CGUI + 0x58 - 0x18005268A), "before each game screen -> cgui_before_screen_tramp")
    o_after = va_to_file_off(pe, 0x180052694)
    check_no_reloc_overlap(reloc_ranges, o_after, 6, "after each game screen -> cgui_after_screen_tramp")
    hud_patch(0x180052694, b"\xff\x15\xb6\x5d\x36\x00",
              b"\xe8" + struct.pack("<i", CGUI + 0x68 - 0x180052699) + b"\x90", "after each game screen -> cgui_after_screen_tramp")
    # Tab UI: ours is drawn and gets the keys instead of the client's old one, still switched with the HUD's "TabGui".
    for va, old, entry, what in [
        (0x180053196, 0x1801F42F0, 0xB0, "TabGui::render call -> cgui_tab_render"),
        (0x1800AFA11, 0x1801F4A50, 0xB8, "TabGui key released call -> cgui_tab_key"),
        (0x1800AFAA3, 0x1801F4A50, 0xB8, "TabGui key pressed call -> cgui_tab_key"),
    ]:
        check_no_reloc_overlap(reloc_ranges, va_to_file_off(pe, va), 5, what)
        hud_patch(va, b"\xe8" + struct.pack("<i", old - (va + 5)), b"\xe8" + struct.pack("<i", CGUI + entry - (va + 5)), what)
    # The HUD's FPS, coordinates ... boxes start six rows down, below the old one: read that number from where ours writes it.
    hud_patch(0x1801D6D4B, bytes.fromhex("f3440f1005") + struct.pack("<i", 0x1802FE868 - 0x1801D6D54),
              bytes.fromhex("f3440f1005") + struct.pack("<i", CGUI + 0xA8 - 0x1801D6D54), "HUD boxes start below the Tab UI")
    # CameraNoClip: the hook on "hide what can't be seen" asks it first (yorune_extras_26_71.c, +0x08).
    check_no_reloc_overlap(reloc_ranges, va_to_file_off(pe, 0x1800AAF04), 5, "culling hook")
    hud_patch(0x1800AAF04, bytes.fromhex("89d64889cf"), b"\xe8" + struct.pack("<i", CGUI + EXTRAS_OFF + 8 - 0x1800AAF09),
              "culling hook start -> CameraNoClip's answer")
    # Mouse cancel gate: swallow Minecraft clicks/scrolls whenever the main-menu Yorune menu or button is hit.
    o_mblk = va_to_file_off(pe, 0x1800AFD6F)
    check_no_reloc_overlap(reloc_ranges, o_mblk, 16, "mouse cancel gate -> cgui_should_block_mouse")
    hud_patch(
        0x1800AFD6F,
        bytes.fromhex("488b0d22ad3000488b01ff90c8000000"),
        bytes.fromhex("400fb6ce") + b"\xe8" + struct.pack("<i", CGUI + 0x80 - 0x1800AFD78) + b"\x90" * 7,
        "mouse cancel gate -> cgui_should_block_mouse",
    )
    # The game takes the mouse, unless the menu is open: nor while the emote wheel or the Locker is. The same question, asked as if for a click.
    check_no_reloc_overlap(reloc_ranges, va_to_file_off(pe, 0x1800AF648), 16, "grab mouse gate -> cgui_should_block_mouse")
    hud_patch(
        0x1800AF648,
        bytes.fromhex("488b0d89b43000488b01ff90c8000000"),
        bytes.fromhex("b901000000") + b"\xe8" + struct.pack("<i", CGUI + 0x80 - 0x1800AF652) + b"\x90" * 6,
        "grab mouse gate -> cgui_should_block_mouse",
    )
    for va, detour, entry, what in [
        (0x1800A727C, 0x180058830, 0x60, "drawNineslice detour -> cgui_nineslice_tramp"),
    ]:
        hud_patch(va, b"\x48\x8d\x15" + struct.pack("<i", detour - (va + 7)),
                  b"\x48\x8d\x15" + struct.pack("<i", CGUI + entry - (va + 7)), what)
    # NoFilter on/off wrote to MinecraftGame+0x1C8 without checking that it exists yet, which crashed
    # when a saved config switched it on during start-up. Same code plus a null check, in the padding.
    for va, val in [(0x18019EB50, 0), (0x18019EB70, 1)]:
        load = b"\x48\x8b\x05" + struct.pack("<i", 0x1803BA1C8 - (va + 7)) + bytes.fromhex("488b80c8010000")
        store = bytes([0xC6, 0x40, 0x18, val])
        hud_patch(va, load + store + b"\xc3" + b"\xcc" * 5, load + bytes.fromhex("4885c07404") + store + b"\xc3",
                  f"NoFilter {'off' if val else 'on'}: null check")
    manifest["hud_hooks"] = hud_hooks

    # 6h. Rename the client everywhere the player or their disk can see it (same lengths).
    #     Still pointing at upstream on purpose: the GitHub address the client downloads
    #     optional sound and picture files from.
    manifest["rename"] = []

    def rename_at(off, old, new, what):
        assert len(old) == len(new) and bytes(buf[off:off + len(old)]) == old, f"{what}: unexpected bytes at {hex(off)}"
        check_no_reloc_overlap(reloc_ranges, off, len(old), what)
        buf[off:off + len(new)] = new
        manifest["rename"].append({"file_offset": hex(off), "what": what, "old": old.hex(), "new": new.hex()})

    best_old = OLD_NAME + b" - the best minecraft bedrock utility mod - github.com/" + OLD_NAME + b"-Updated"
    best_new = b"Yorune - a minecraft bedrock utility mod with a cat hood".ljust(len(best_old))
    for old, new, count in [
        (b"[{}" + OLD_NAME + b"{}]", b"[{}Yorune{}]", 23),
        (b"Set the prefix for " + OLD_NAME + b" commands", b"Set the prefix for Yorune commands", 1),
        (b"Opens the " + OLD_NAME + b" folder", b"Opens the Yorune folder", 1),
        (b"Displays the " + OLD_NAME + b" banner", b"Displays the Yorune banner", 1),
        (best_old, best_new, 1),
        (b"%localappdata%\\" + OLD_NAME + b"\\Skins", b"%localappdata%\\Yorune\\Skins", 1),
        (b"\x00" + OLD_NAME + b"\x00", b"\x00Yorune\x00", 1),            # "from" field written into saved configs
    ]:
        found = buf.count(old)
        assert found == count, f"{old!r}: expected {count}, found {found}"
        pos = buf.find(old)
        while pos != -1:
            rename_at(pos, old, new, new.decode("ascii", "replace").strip("\x00 "))
            pos = buf.find(old, pos + len(old))

    # Title-screen credits (scrambled text): blanked. The names are listed in the launcher instead,
    # because the license asks for the credit to stay somewhere.
    cred_off = va_to_file_off(pe, 0x1802FB480)
    cred_key = bytes.fromhex("3191f19d4949bd7d")
    cred_len = 0x99
    cred_old = bytes(b ^ cred_key[i % 8] for i, b in enumerate(buf[cred_off:cred_off + cred_len]))
    assert cred_old.startswith(OLD_NAME + b" - by Intop, marioCST") and cred_old.endswith(b"Strayings\x00")
    cred_new = b"\x00" * cred_len
    rename_at(cred_off, bytes(buf[cred_off:cred_off + cred_len]),
              bytes(b ^ cred_key[i % 8] for i, b in enumerate(cred_new)), "title-screen credits (now in the launcher's Settings)")

    # Names the compiler stored scrambled (value XOR key) or inline in the code.
    def xor8(text, key):
        return struct.pack("<Q", struct.unpack("<Q", text)[0] ^ key)

    for va, old, new, what in [
        (0x18000737B, xor8(b"\\" + OLD_NAME + b"\\", 0x8183FDA96F799353), xor8(b"\\Yorune\\", 0x8183FDA96F799353), "data folder name"),
        (0x18005B327, xor8(OLD_NAME + b" \x00", 0x5B2365D5D99729E9), xor8(b"Yorune \x00", 0x5B2365D5D99729E9), "on-screen client name"),
        # The watermark is 7 bytes with a widened key; only the letters that change matter.
        (0x180055324, b"\x69\x26\x15\x28\xca\x1d", bytes(e ^ a ^ b for e, a, b in zip(b"\x69\x26\x15\x28\xca\x1d", OLD_NAME, b"Yorune")), "watermark name"),
        (0x180057803, bytes.fromhex("dbe6cbe802e9"), bytes(e ^ a ^ b for e, a, b in zip(bytes.fromhex("dbe6cbe802e9"), OLD_NAME, b"Yorune")), "(c) line"),
        (0x1800552DE, xor8(b"B O R I ", 0xB129A74F0B2F6BCB), xor8(b"Y O R U ", 0xB129A74F0B2F6BCB), "title screen name (first half)"),
        (0x1800552F3, bytes(k ^ c for k, c in zip(struct.pack("<I", 0x0B2F6BCB), b"O N\x00")), bytes(k ^ c for k, c in zip(struct.pack("<I", 0x0B2F6BCB), b"N E\x00")), "title screen name (second half)"),
        (0x18000A1FA, OLD_NAME.lower() + b"_l", b"yorune_l", "logger name (first half)"),
        (0x18000A20B, b"n_logger", b"e_logger", "logger name (second half)"),
    ]:
        rename_at(va_to_file_off(pe, va), old, new, what)

    # 7. Recalculate PE OptionalHeader CheckSum
    pe_out = pefile.PE(data=bytes(buf))
    new_checksum = pe_out.generate_checksum()
    cs_off = pe.OPTIONAL_HEADER.get_file_offset() + 64
    old_checksum = struct.unpack_from("<I", buf, cs_off)[0]
    struct.pack_into("<I", buf, cs_off, new_checksum)

    pe_verify = pefile.PE(data=bytes(buf))
    assert pe_verify.verify_checksum(), "Final PE checksum verification failed!"

    with open(OUT_DLL, "wb") as f:
        f.write(buf)

    manifest["counts"] = {
        "version_check": len(manifest["version_check"]),
        "companion_offsets": len(manifest["companion_offsets"]),
        "get_local_player_vt": len(manifest["get_local_player_vt"]),
        "client_instance_members": len(manifest["client_instance_members"]),
        "signature_resolvers_total": len(manifest["signature_resolvers"]),
        "signature_resolvers_resolved": resolved_sig_count,
        "signature_resolvers_zeroed": zeroed_sig_count,
        "null_safety_guards": len(manifest["null_safety_guards"]),
        "entt_page_patches": len(manifest["entt_page_patches"]),
        "old_checksum": hex(old_checksum),
        "new_checksum": hex(new_checksum),
    }

    with open(MANIFEST_JSON, "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2)

    print("SUCCESS: Built", OUT_DLL)
    print(json.dumps(manifest["counts"], indent=2))


if __name__ == "__main__":
    main()
