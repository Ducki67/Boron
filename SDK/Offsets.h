#pragma once
#include "Memcury.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <string>

namespace SDK
{
    struct FVersionInfo
    {
        double EngineVersion = 0.f;
        double FortniteVersion = 0.f;
    };
    struct FStringNoOps
    {
        wchar_t* Data;
        int32_t NumElements;
        int32_t MaxElements;
    };
    inline FVersionInfo VersionInfo{};

    namespace Offsets
    {
        inline uint64_t Realloc = 0;
        inline uint64_t AppendString = 0;
        inline uint64_t ToString = 0;
        inline uint64_t ProcessEventVft = 0;
        inline uint64_t GObjectsChunked = 0;
        inline uint64_t GObjectsUnchunked = 0;
        inline uint64_t Step = 0;
        inline uint64_t StepExplicitProperty = 0;
        inline uint64_t GetInterfaceAddress = 0;
        inline uint64_t StaticFindObject = 0;
        inline uint64_t StaticLoadObject = 0;
        inline uint64_t FNameConstructor = 0;
        inline uint64_t SpawnActor = 0;

        inline uint32_t Offset_Internal = 0;
        inline uint32_t ElementSize = 0;
        inline uint32_t PropertyFlags = 0;
        inline uint32_t PropertiesSize = 0;
        inline uint32_t Super = 0;
        inline uint32_t FieldMask = 0;
        inline uint32_t Children = 0;
        inline uint32_t FField_Next = 0;
        inline uint32_t FField_Name = 0;
        inline uint32_t ExecFunction = 0;
        inline uint32_t FFrame_PropertyChainForCompiledIn = 0;
        inline uint32_t FFrame_CurrentNativeFunction = 0;
        inline uint32_t FFrame_Next = 0;
        inline uint32_t UObjectFlags = 0x8;
        inline uint32_t UObjectIndex = 0xC;
        inline uint32_t UObjectName = 0x18;
        inline uint32_t UObjectClass = 0x10;
        inline uint32_t UObjectOuter = 0x20;
        inline uint32_t ObjectItemSize = 0x18;
        inline uint32_t ChildProperties = 0x50;
        inline uint32_t UEnumNames = 0x40;
        inline uint32_t CastFlags = 0;
        inline uint32_t ObjectItemObject = 0x0;
        inline uint32_t ObjectItemFlags = 0x8;
        inline uint32_t ObjectItemSerial = 0x10;
        inline uint32_t FieldClass = 0x8;
        inline uint32_t ObjArrayObjects = 0x18;
        inline uint32_t ObjArrayNum = 0x8;
        inline uint32_t ObjArrayMax = 0xC;
        inline int32_t ObjArrayNumChunks = 0x14;
        inline uint32_t FNameIndexKey = 0;
        inline bool bEncryptedObjectArray = false;
        inline bool bIsAUsesSuper = false;
        inline uint64_t FortniteCL = 0;
        inline bool IsSeason34() { return FortniteCL == 41753727 || FortniteCL == 41588354; }
        inline bool Is3400() { return FortniteCL == 40085084 || FortniteCL == 40567068 || FortniteCL == 40965447; }
        inline bool IsItemShape34() { return IsSeason34() || Is3400(); }
        inline uint64_t EquipOffhandItem()
        {
            switch (FortniteCL)
            {
            case 41753727: return 0xD167034;
            case 41588354: return 0xC809558;
            case 40965447: return 0xD170004;
            case 40567068: return 0xCAFF0B8;
            case 40085084: return 0xCE5A194;
            }
            return 0;
        }
        inline bool Is3300() { return FortniteCL == 38324112 || FortniteCL == 38504598 || FortniteCL == 38630093 || FortniteCL == 38773622 || FortniteCL == 39082670 || Is3400(); }
        inline bool Is3310() { return FortniteCL == 38630093 || FortniteCL == 38773622 || FortniteCL == 39082670 || Is3400(); }
        inline uint64_t Cl3300(uint64_t Rva)
        {
            if (FortniteCL == 40965447)
            {
                switch (Rva)
                {
                case 0x33AA438: return 0x4FBA244;
                case 0x442A8F8: return 0x5C2AD64;
                case 0x442A884: return 0x5C2ABD8;
                case 0x54B31F0: return 0x7627570;
                case 0x31A0C7A: return 0x3E79750;
                case 0x135956C9: return 0x175833D9;
                case 0x13595659: return 0x1758335E;
                case 0x2C5ABEC: return 0x3F2C7CC;
                case 0x3A44A1C: return 0x34B7794;
                case 0x74EDD1C: return 0xA75E074;
                case 0x19C85F8: return 0x4409204;
                case 0x191FCB8: return 0x38E5068;
                case 0x805BA30: return 0xB3D08FC;
                case 0x23CB304: return 0x5DC3BB0;
                case 0xA04EC24: return 0xD902D1C;
                case 0x72BFCCC: return 0xA4DAC54;
                case 0x1958B18: return 0x2A16314;
                case 0x71E6014: return 0xA3CA2E4;
                case 0x93CD10C: return 0xCA1AE24;
                case 0x72BF388: return 0xA4D9F6C;
                case 0x2A339CC: return 0x38B1298;
                case 0x535A3C0: return 0x6C72230;
                case 0x19F88A4: return 0x3916170;
                case 0x987CAE8: return 0xCF8F3AC;
                case 0x91135DC: return 0xC72D698;
                case 0x998075C: return 0xD0C0404;
                case 0x805A6D0: return 0xB3CF8F0;
                case 0x9983C5C: return 0xD0C5468;
                case 0x816A694: return 0xB4B2B20;
                case 0x33EBB20: return 0x48ADEF4;
                case 0x97FEA04: return 0xCF091DC;
                case 0x9DE19B8: return 0xD5FB14C;
                case 0x996ACE0: return 0xD0A3EA0;
                case 0x947C000: return 0xCADBF18;
                case 0x947E3CC: return 0xCADF6B0;
                case 0xA600B9C: return 0xE039B48;
                case 0x9DEFF08: return 0xD60BC90;
                default: return 0;
                }
            }
            if (FortniteCL == 40567068)
            {
                switch (Rva)
                {
                case 0x33AA438: return 0x3CCD904;
                case 0x442A8F8: return 0x563CE30;
                case 0x442A884: return 0x563CCB0;
                case 0x54B31F0: return 0x7024790;
                case 0x31A0C7A: return 0x502AD77;
                case 0x135956C9: return 0x16FB5069;
                case 0x13595659: return 0x16FB4FED;
                case 0x2C5ABEC: return 0x389928C;
                case 0x3A44A1C: return 0x3B4D5A8;
                case 0x74EDD1C: return 0xA191CD0;
                case 0x19C85F8: return 0x3E3B878;
                case 0x191FCB8: return 0x29D4CD8;
                case 0x805BA30: return 0xAE110CC;
                case 0x23CB304: return 0x57C63E0;
                case 0xA04EC24: return 0xD2A964C;
                case 0x72BFCCC: return 0x9F121B0;
                case 0x1958B18: return 0x28FC220;
                case 0x71E6014: return 0x9DFF0C0;
                case 0x93CD10C: return 0xC38C20C;
                case 0x72BF388: return 0x9F114C8;
                case 0x2A339CC: return 0x327FCA8;
                case 0x535A3C0: return 0x666E930;
                case 0x19F88A4: return 0x243E7A4;
                case 0x987CAE8: return 0xC915C38;
                case 0x91135DC: return 0xC096B34;
                case 0x998075C: return 0xCA4CA34;
                case 0x805A6D0: return 0xAE0FFD0;
                case 0x9983C5C: return 0xCA51F24;
                case 0x816A694: return 0xAEFA368;
                case 0x33EBB20: return 0x42B927C;
                case 0x97FEA04: return 0xC88C348;
                case 0x9DE19B8: return 0xCF9D6F8;
                case 0x996ACE0: return 0xCA2F6D8;
                case 0x947C000: return 0xC4501E8;
                case 0x947E3CC: return 0xC453A2C;
                case 0xA600B9C: return 0xD9EA4A0;
                case 0x9DEFF08: return 0xCFAE62C;
                default: return 0;
                }
            }
            if (FortniteCL == 40085084)
            {
                switch (Rva)
                {
                case 0x33AA438: return 0x41DE0B0;
                case 0x442A8F8: return 0x5B1C63C;
                case 0x442A884: return 0x5B1C4B4;
                case 0x54B31F0: return 0x73F8C00;
                case 0x31A0C7A: return 0x50F49A7;
                case 0x135956C9: return 0x17310E39;
                case 0x13595659: return 0x17310DBE;
                case 0x2C5ABEC: return 0x3E1A420;
                case 0x3A44A1C: return 0x3BAD730;
                case 0x74EDD1C: return 0xA411FE0;
                case 0x19C85F8: return 0x384DA0C;
                case 0x191FCB8: return 0x25C15C8;
                case 0x805BA30: return 0xB098810;
                case 0x23CB304: return 0x5CA8074;
                case 0xA04EC24: return 0xD60EF58;
                case 0x72BFCCC: return 0xA187854;
                case 0x1958B18: return 0x2C391E4;
                case 0x71E6014: return 0xA074FB8;
                case 0x93CD10C: return 0xC6E5A2C;
                case 0x72BF388: return 0xA186B6C;
                case 0x2A339CC: return 0x438BCB4;
                case 0x535A3C0: return 0x6AD8B90;
                case 0x19F88A4: return 0x2B419E8;
                case 0x987CAE8: return 0xCC6D43C;
                case 0x91135DC: return 0xC3EC668;
                case 0x998075C: return 0xCDA6C6C;
                case 0x805A6D0: return 0xB09785C;
                case 0x9983C5C: return 0xCDABD00;
                case 0x816A694: return 0xB17FCA0;
                case 0x33EBB20: return 0x47B6534;
                case 0x97FEA04: return 0xCBDED48;
                }
                return 0;
            }

            if (FortniteCL == 39082670)
            {
                switch (Rva)
                {
                case 0x33AA438: return 0x31F5230;
                case 0x442A8F8: return 0x5286944;
                case 0x442A884: return 0x52867C4;
                case 0x54B31F0: return 0x6B4C980;
                case 0x31A0C7A: return 0x544139F;
                case 0x135956C9: return 0x166A6149;
                case 0x13595659: return 0x166A60CE;
                case 0x2C5ABEC: return 0x3463974;
                case 0x3A44A1C: return 0x477F834;
                case 0x74EDD1C: return 0x9AFEDD0;
                case 0x19C85F8: return 0x3175510;
                case 0x191FCB8: return 0x3033B84;
                case 0x805BA30: return 0xA7D89AC;
                case 0x23CB304: return 0x53FF84C;
                case 0xA04EC24: return 0xCC2B3E0;
                case 0x72BFCCC: return 0x9880720;
                case 0x1958B18: return 0x20CCF74;
                case 0x71E6014: return 0x9798C2C;
                case 0x93CD10C: return 0xBD7DC1C;
                case 0x72BF388: return 0x987FDDC;
                case 0x2A339CC: return 0x3A5FDB0;
                case 0x535A3C0: return 0x6240520;
                case 0x19F88A4: return 0x2D402FC;
                case 0x987CAE8: return 0xC2F89F0;
                case 0x91135DC: return 0xEFB1248;
                case 0x998075C: return 0xC42FF38;
                case 0x805A6D0: return 0xA7D78B8;
                case 0x9983C5C: return 0xC434198;
                case 0x816A694: return 0xA9116D8;
                case 0x33EBB20: return 0x3FC5F88;
                case 0x1BF7B58: return 0x26C73F8;
                case 0x97FEA04: return 0xC26F78C;
                }
                return 0;
            }

            if (FortniteCL == 38773622)
            {
                switch (Rva)
                {
                case 0x33AA438: return 0x3F9BA70;
                case 0x442A8F8: return 0x51E734C;
                case 0x442A884: return 0x51E7184;
                case 0x54B31F0: return 0x6AE5740;
                case 0x31A0C7A: return 0x6E62419;
                case 0x135956C9: return 0x16843069;
                case 0x13595659: return 0x16842FEE;
                case 0x2C5ABEC: return 0x362FE30;
                case 0x3A44A1C: return 0x461D6C0;
                case 0x74EDD1C: return 0xA0460FC;
                case 0x19C85F8: return 0x31B8530;
                case 0x191FCB8: return 0x2B4D044;
                case 0x805BA30: return 0xAD5F988;
                case 0x23CB304: return 0x3344D5C;
                case 0xA04EC24: return 0xD06F194;
                case 0x72BFCCC: return 0x9DB74B0;
                case 0x1958B18: return 0x262A058;
                case 0x71E6014: return 0x9CD5104;
                case 0x93CD10C: return 0xC24F3E8;
                case 0x72BF388: return 0x9DB6B6C;
                case 0x2A339CC: return 0x3BF47A8;
                case 0x535A3C0: return 0x61B5660;
                case 0x19F88A4: return 0x209A250;
                case 0x987CAE8: return 0xC7995D4;
                case 0x91135DC: return 0xBF92A94;
                case 0x998075C: return 0xC8C6F88;
                case 0x805A6D0: return 0xAD5E95C;
                case 0x9983C5C: return 0xC8CACDC;
                case 0x816A694: return 0x6837028;
                case 0x33EBB20: return 0x334ADE0;
                case 0x1BF7B58: return 0x2AA7EC4;
                case 0x97FEA04: return 0xC716668;
                }
                return 0;
            }

            if (FortniteCL == 38630093)
            {
                switch (Rva)
                {
                case 0x33AA438: return 0x43A666C;
                case 0x442A8F8: return 0x56080B0;
                case 0x442A884: return 0x5607EE4;
                case 0x54B31F0: return 0x6FB5210;
                case 0x31A0C7A: return 0x736BD37;
                case 0x135956C9: return 0x16F46F69;
                case 0x13595659: return 0x16F46EEE;
                case 0x2C5ABEC: return 0x2AD9E80;
                case 0x3A44A1C: return 0x4A330E8;
                case 0x74EDD1C: return 0xA6919FC;
                case 0x19C85F8: return 0x39C1E34;
                case 0x191FCB8: return 0x2403E98;
                case 0x805BA30: return 0xB3B65B0;
                case 0x23CB304: return 0x313E33C;
                case 0xA04EC24: return 0xD6FCD3C;
                case 0x72BFCCC: return 0xA401D1C;
                case 0x1958B18: return 0x24F3F6C;
                case 0x71E6014: return 0xA31DBA8;
                case 0x93CD10C: return 0xC8B62D8;
                case 0x72BF388: return 0xA4013D8;
                case 0x2A339CC: return 0x30E9A7C;
                case 0x535A3C0: return 0x65BEF70;
                case 0x19F88A4: return 0x2906AE8;
                case 0x987CAE8: return 0xCE0D6F8;
                case 0x91135DC: return 0xC5F227C;
                case 0x998075C: return 0xCF3CCFC;
                case 0x805A6D0: return 0xB3B5590;
                case 0x9983C5C: return 0xCF40B24;
                case 0x816A694: return 0x6CC9010;
                case 0x33EBB20: return 0x4366928;
                case 0x1BF7B58: return 0x24AF444;
                case 0x97FEA04: return 0xCD88D40;
                }
                return 0;
            }

            if (FortniteCL != 38504598)
                return Rva;

            switch (Rva)
            {
                case 0x442A8F8: return 0x4420A9C;
                case 0x442A884: return 0x4420A28;
                case 0x54B31F0: return 0x54916A0;
                case 0x31A0C7A: return 0x216C172;
                case 0x2DD27A8: return 0x2DCA900;
                case 0x135956C9: return 0x135B5749;
                case 0x13595659: return 0x135B56D9;
                case 0x2C5ABEC: return 0x2C7A528;
                case 0x3A44A1C: return 0x3A44924;
                case 0x33AA438: return 0x33B3BCC;
                case 0x74EDD1C: return 0x74CDE24;
                case 0x19C85F8: return 0x26C5D08;
                case 0x191FCB8: return 0x23F5DE0;
                case 0x816A694: return 0x8150638;
                case 0x805BA30: return 0x8040C44;
                case 0x97FEA04: return 0x97EB954;
                case 0x23CB304: return 0x29D2EC0;
                case 0xA04EC24: return 0xA0431AC;
                case 0x72BFCCC: return 0x729EA60;
                case 0x1958B18: return 0x16023F0;
                case 0x71E6014: return 0x71C51F8;
                case 0x93CD10C: return 0x93B63CC;
                case 0x72BF388: return 0x729E11C;
                case 0x2A339CC: return 0x2EF7B64;
                case 0x535A3C0: return 0x5336A50;
                case 0x1BF7B58: return 0x1D94D90;
                case 0x33EBB20: return 0x1E6F9A4;
                case 0x19F88A4: return 0x1E537EC;
                case 0x36A56A8: return 0x3686B64;
                case 0x987CAE8: return 0x986A140;
                case 0x91135DC: return 0x90FB63C;
                case 0x998075C: return 0x996EF48;
                case 0x805A6D0: return 0x803F8E8;
                case 0x9983C5C: return 0x99723B4;
                case 0x535C3DC: return 0x5338A5C;
                case 0x15D6C4C: return 0x165A858;
                case 0x1870C8C: return 0x16497FC;
                case 0x136F9E40: return 0x13719F68;
                case 0x1A023B8: return 0x17F107C;
                case 0x18CB344: return 0x1E2699C;
                case 0x1788D50: return 0x15F1CFC;
                case 0x17FEE00: return 0x17A8760;
                case 0x1AA1F70: return 0x28E7210;
                case 0x15D7238: return 0x165AE50;
                case 0x1F8A940: return 0x23B1CE4;
                case 0xCB53684: return 0xCB6CD90;
            }

            return Rva;
        }
    } // namespace Offsets

    struct FReflectionCrypto
    {
        uint8_t ObjectsRotate = 0;
        uint64_t ObjectsSubtract = 0;
        uint8_t ObjectRotate = 0;
        uint64_t ObjectSubtract = 0;
        uint32_t NumElementsXor = 0;
        uint32_t MaxElementsXor = 0;
        uint32_t NumChunksXor = 0;
        uint32_t MaxChunksXor = 0;
        uint32_t IndexXor = 0;
        uint8_t FieldRotate = 0;
        uint64_t FieldSubtract = 0;
        uint8_t FieldClassRotate = 0;
        uint64_t FieldClassSubtract = 0;
        uint32_t ElementSizeXor = 0;
        uint32_t PropertyOffsetXor = 0;
        uint32_t StructSizeXor = 0;
        uint8_t PropertyFlagsRotate = 0;
        uint64_t PropertyFlagsSubtract = 0;
        uint8_t CastFlagsRotate = 0;
        uint64_t CastFlagsSubtract = 0;
        bool bXorRorNot = false;
        bool bRor3Scheme = false;
        bool bXorRorScheme = false;
        bool bSwapXorScheme = false;
        bool bRotSubPointers = false;
        uint8_t XorRorRotate = 0;
        uint32_t FNameIndexXor = 0;
        uint64_t ObjectsNotXor = 0;
        uint64_t ObjectXor = 0;
        uint32_t NumElementsAdd = 0;
        uint32_t IndexSub = 0;
        uint64_t FieldDecXor = 0;
        uint64_t FieldClassXor = 0;
        uint32_t ElementSizeSub = 0;
        uint32_t PropertyOffsetAdd = 0;
        uint32_t StructSizeSub = 0;
        uint64_t PropertyFlagsNotXor = 0;
        uint64_t CastFlagsNotXor = 0;
        uint32_t FNameIndexSub = 0;
    };

    inline FReflectionCrypto Crypto{};

    inline uint64_t Ror64(uint64_t Value, uint8_t Count)
    {
        Count &= 63;
        return Count ? (Value >> Count) | (Value << (64 - Count)) : Value;
    }

    inline uint64_t DecryptValue(uint64_t Stored, uint8_t Rotate, uint64_t Subtract)
    {
        if (Crypto.bSwapXorScheme)
        {
            if (Rotate & 0x80)
                return (Ror64(Stored - 1, 32) ^ Subtract) + 1;

            return Ror64(Stored, 32) ^ Subtract;
        }

        if (Crypto.bXorRorNot)
        {
            if (Rotate & 0x80)
                return 0 - Ror64((Stored - 1) ^ Subtract, Rotate);

            return ~Ror64(Stored ^ Subtract, Rotate);
        }

        if (Rotate & 0x80)
            return Ror64(Stored - 1, Rotate) - Subtract;

        return Ror64(Stored, Rotate) - Subtract;
    }

    inline uint64_t DecryptPointer(uint64_t Stored, uint8_t Rotate, uint64_t Subtract)
    {
        return Stored ? DecryptValue(Stored, Rotate, Subtract) : 0;
    }

    inline uint32_t Ror32(uint32_t Value, uint8_t Count)
    {
        Count &= 31;
        return Count ? (Value >> Count) | (Value << (32 - Count)) : Value;
    }

    inline uint64_t DecryptFieldPtr3(uint64_t Stored)
    {
        return Stored ? ((Stored - 1) ^ Crypto.FieldDecXor) + 1 : 0;
    }

    inline uint32_t ReadPropertyOffset(const void* Prop)
    {
        if (Crypto.bXorRorScheme)
            return Ror32(*(const uint32_t*)((const uint8_t*)Prop + Offsets::Offset_Internal) ^ Crypto.PropertyOffsetXor, Crypto.XorRorRotate);

        if (Crypto.bRor3Scheme)
            return Ror32(*(const uint32_t*)((const uint8_t*)Prop + Offsets::Offset_Internal), 3) + Crypto.PropertyOffsetAdd;

        return *(const uint32_t*)((const uint8_t*)Prop + Offsets::Offset_Internal) ^ Crypto.PropertyOffsetXor;
    }

    inline uint64_t ReadPropertyFlags(const void* Prop)
    {
        if (Crypto.bRor3Scheme && !Crypto.bRotSubPointers)
            return ~*(const uint64_t*)((const uint8_t*)Prop + Offsets::PropertyFlags) ^ Crypto.PropertyFlagsNotXor;

        return DecryptValue(*(const uint64_t*)((const uint8_t*)Prop + Offsets::PropertyFlags), Crypto.PropertyFlagsRotate, Crypto.PropertyFlagsSubtract);
    }

    inline uint32_t ReadElementSize(const void* Prop)
    {
        if (Crypto.bXorRorScheme)
            return Ror32(*(const uint32_t*)((const uint8_t*)Prop + Offsets::ElementSize) ^ Crypto.ElementSizeXor, Crypto.XorRorRotate);

        if (Crypto.bRor3Scheme)
            return Ror32(*(const uint32_t*)((const uint8_t*)Prop + Offsets::ElementSize), 3) - Crypto.ElementSizeSub;

        return *(const uint32_t*)((const uint8_t*)Prop + Offsets::ElementSize) ^ Crypto.ElementSizeXor;
    }

    inline int32_t ReadStructSize(const void* Struct)
    {
        if (Crypto.bXorRorScheme)
            return (int32_t)Ror32(*(const uint32_t*)((const uint8_t*)Struct + Offsets::PropertiesSize) ^ Crypto.StructSizeXor, Crypto.XorRorRotate);

        if (Crypto.bRor3Scheme)
            return (int32_t)(Ror32(*(const uint32_t*)((const uint8_t*)Struct + Offsets::PropertiesSize), 3) - Crypto.StructSizeSub);

        return (int32_t)(*(const uint32_t*)((const uint8_t*)Struct + Offsets::PropertiesSize) ^ Crypto.StructSizeXor);
    }

    inline void* ReadFieldPtr(const void* Base, uint32_t Offset)
    {
        if (Crypto.bRor3Scheme && !Crypto.bRotSubPointers)
            return (void*)DecryptFieldPtr3(*(const uint64_t*)((const uint8_t*)Base + Offset));

        return (void*)DecryptPointer(*(const uint64_t*)((const uint8_t*)Base + Offset), Crypto.FieldRotate, Crypto.FieldSubtract);
    }

    inline void* ReadFieldClass(const void* Field)
    {
        if (Crypto.bRor3Scheme && !Crypto.bRotSubPointers)
            return (void*)(*(const uint64_t*)((const uint8_t*)Field + Offsets::FieldClass) ^ Crypto.FieldClassXor);

        return (void*)DecryptPointer(*(const uint64_t*)((const uint8_t*)Field + Offsets::FieldClass), Crypto.FieldClassRotate, Crypto.FieldClassSubtract);
    }

    inline int32_t ReadObjectIndex(const void* Object)
    {
        if (Crypto.bXorRorScheme)
            return (int32_t)Ror32(*(const uint32_t*)((const uint8_t*)Object + Offsets::UObjectIndex) ^ Crypto.IndexXor, Crypto.XorRorRotate);

        if (Crypto.bRor3Scheme)
            return (int32_t)(Ror32(*(const uint32_t*)((const uint8_t*)Object + Offsets::UObjectIndex), 3) - Crypto.IndexSub);

        return (int32_t)(*(const uint32_t*)((const uint8_t*)Object + Offsets::UObjectIndex) ^ Crypto.IndexXor);
    }

    inline void ApplyEncryptedBuildLayout()
    {
        if (Offsets::FortniteCL == 41588354)
        {
            Offsets::UEnumNames = 0x50;
            Offsets::UObjectFlags = 0xC;
            Offsets::UObjectName = 0x8;
            Offsets::UObjectClass = 0x10;
            Offsets::UObjectIndex = 0x18;
            Offsets::UObjectOuter = 0x20;
            Offsets::Super = 0x40;
            Offsets::Children = 0x68;
            Offsets::ChildProperties = 0x78;
            Offsets::PropertiesSize = 0x60;
            Offsets::Offset_Internal = 0x3C;
            Offsets::PropertyFlags = 0x30;
            Offsets::ElementSize = 0x2C;
            Offsets::CastFlags = 0x1F8;
            Offsets::FieldClass = 0x18;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x20;
            Offsets::FieldMask = 0x68;
            Offsets::ExecFunction = 0xD8;
            Offsets::ObjectItemObject = 0x8;
            Offsets::ObjectItemFlags = 0x10;
            Offsets::ObjectItemSerial = 0x18;
            Offsets::ObjectItemSize = 0x20;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0x1C;
            Offsets::ObjArrayMax = 0x1C;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bRor3Scheme = true;
            Crypto.bXorRorScheme = true;
            Crypto.XorRorRotate = 14;
            Crypto.ObjectsNotXor = 0x9EFBD667;
            Crypto.ObjectXor = 0xFFFFFFFF14618214;
            Crypto.NumElementsXor = 0xDEC7D55B;
            Crypto.IndexXor = 0xA5A59257;
            Crypto.FieldDecXor = 0xFFFFFFFF783862AA;
            Crypto.FieldClassXor = 0xFFFFFFFF7D187BCA;
            Crypto.ElementSizeXor = 0x891470D5;
            Crypto.PropertyOffsetXor = 0x88C13BF5;
            Crypto.StructSizeXor = 0xE44E583B;
            Crypto.PropertyFlagsNotXor = 0xC90A0A39;
            Crypto.CastFlagsNotXor = 0x6D17A217;
            Crypto.FNameIndexXor = 0x69C00DE3;
            return;
        }

        if (Offsets::FortniteCL == 41753727)
        {
            Offsets::UObjectFlags = 0x8;
            Offsets::UObjectName = 0xC;
            Offsets::UObjectOuter = 0x10;
            Offsets::UObjectIndex = 0x18;
            Offsets::UObjectClass = 0x20;
            Offsets::Super = 0x40;
            Offsets::Children = 0x60;
            Offsets::ChildProperties = 0x48;
            Offsets::PropertiesSize = 0x5C;
            Offsets::Offset_Internal = 0x3C;
            Offsets::PropertyFlags = 0x40;
            Offsets::ElementSize = 0x2C;
            Offsets::CastFlags = 0x118;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x24;
            Offsets::FieldMask = 0x6A;
            Offsets::ExecFunction = 0xD8;
            Offsets::ObjectItemObject = 0x8;
            Offsets::ObjectItemFlags = 0x10;
            Offsets::ObjectItemSerial = 0x14;
            Offsets::ObjectItemSize = 0x20;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0x8;
            Offsets::ObjArrayMax = 0x8;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bRor3Scheme = true;
            Crypto.ObjectsNotXor = 0xAF96B086;
            Crypto.ObjectXor = 0xFFFFFFFF232FCB19;
            Crypto.NumElementsAdd = 0x93E9A9AA;
            Crypto.IndexSub = 0xF4F65A2E;
            Crypto.FieldDecXor = 0xFFFFFFFF3BAD836F;
            Crypto.FieldClassXor = 0xFFFFFFFF923112AB;
            Crypto.ElementSizeSub = 0x938720F0;
            Crypto.PropertyOffsetAdd = 0x50637830;
            Crypto.StructSizeSub = 0x1CA50DE6;
            Crypto.PropertyFlagsNotXor = 0xA6F98E78;
            Crypto.CastFlagsNotXor = 0x6CCF0F58;
            Crypto.FNameIndexSub = 0x79890FE1;
            return;
        }

        if (Offsets::FortniteCL == 40965447)
        {
            Offsets::UEnumNames = 0x40;
            Offsets::UObjectFlags = 0x18;
            Offsets::UObjectName = 0xC;
            Offsets::UObjectOuter = 0x20;
            Offsets::UObjectIndex = 0x8;
            Offsets::UObjectClass = 0x10;
            Offsets::Super = 0x40;
            Offsets::Children = 0x60;
            Offsets::ChildProperties = 0x48;
            Offsets::PropertiesSize = 0x5C;
            Offsets::Offset_Internal = 0x3C;
            Offsets::PropertyFlags = 0x40;
            Offsets::ElementSize = 0x28;
            Offsets::CastFlags = 0;
            Offsets::FieldClass = 0x18;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x24;
            Offsets::FieldMask = 0x6A;
            Offsets::ObjectItemObject = 0x10;
            Offsets::ObjectItemFlags = 0x18;
            Offsets::ObjectItemSerial = 0x8;
            Offsets::ObjectItemSize = 0x20;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0xC;
            Offsets::ObjArrayMax = 0xC;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bRor3Scheme = true;
            Crypto.bRotSubPointers = true;
            Crypto.ObjectsRotate = 24;
            Crypto.ObjectsSubtract = 0x57B6F24E;
            Crypto.ObjectRotate = 17;
            Crypto.ObjectSubtract = 0x59CEC914;
            Crypto.NumElementsAdd = 0xD158DC36;
            Crypto.IndexSub = 0xD2FC45AE;
            Crypto.FieldRotate = 62 | 0x80;
            Crypto.FieldSubtract = 0xA61D3411;
            Crypto.FieldClassRotate = 14;
            Crypto.FieldClassSubtract = 0x53BE81B2;
            Crypto.ElementSizeSub = 0x1D3AEE08;
            Crypto.PropertyOffsetAdd = 0xE6E136F2;
            Crypto.StructSizeSub = 0x8E8AD87C;
            Crypto.PropertyFlagsRotate = 10;
            Crypto.PropertyFlagsSubtract = 0x61C0311A;
            Crypto.FNameIndexSub = 0xEA3ABFC7;
            return;
        }

        if (Offsets::FortniteCL == 40567068)
        {
            Offsets::UEnumNames = 0x30;
            Offsets::UObjectFlags = 0x8;
            Offsets::UObjectName = 0xC;
            Offsets::UObjectOuter = 0x20;
            Offsets::UObjectIndex = 0x18;
            Offsets::UObjectClass = 0x10;
            Offsets::Super = 0x40;
            Offsets::Children = 0x58;
            Offsets::ChildProperties = 0x88;
            Offsets::PropertiesSize = 0x64;
            Offsets::Offset_Internal = 0x64;
            Offsets::PropertyFlags = 0x40;
            Offsets::ElementSize = 0x60;
            Offsets::CastFlags = 0;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x20;
            Offsets::FieldMask = 0x6B;
            Offsets::ObjectItemObject = 0x0;
            Offsets::ObjectItemFlags = 0xC;
            Offsets::ObjectItemSerial = 0x10;
            Offsets::ObjectItemSize = 0x18;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0x18;
            Offsets::ObjArrayMax = 0x18;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorScheme = true;
            Crypto.bSwapXorScheme = true;
            Crypto.XorRorRotate = 0;
            Crypto.ObjectsRotate = 32;
            Crypto.ObjectsSubtract = 0x7D1FB8514BAED405;
            Crypto.ObjectRotate = 32;
            Crypto.ObjectSubtract = 0xF0394C21782778C5;
            Crypto.NumElementsXor = 0x70F18ED1;
            Crypto.MaxElementsXor = 0x70F18ED1;
            Crypto.IndexXor = 0x76AFEBC1;
            Crypto.FieldRotate = 32 | 0x80;
            Crypto.FieldSubtract = 0x64488E3193FCF485;
            Crypto.FieldClassRotate = 32;
            Crypto.FieldClassSubtract = 0x648CCCD12BCFA205;
            Crypto.ElementSizeXor = 0xFC9E0E21;
            Crypto.PropertyOffsetXor = 0x580CBE91;
            Crypto.StructSizeXor = 0xFCE24CC1;
            Crypto.PropertyFlagsRotate = 32;
            Crypto.PropertyFlagsSubtract = 0x08C437A19806AAC5;
            Crypto.FNameIndexXor = 0xB97E0A91;
            return;
        }

        if (Offsets::FortniteCL == 40085084)
        {
            Offsets::UEnumNames = 0x30;
            Offsets::UObjectFlags = 0xC;
            Offsets::UObjectName = 0x18;
            Offsets::UObjectOuter = 0x10;
            Offsets::UObjectIndex = 0x8;
            Offsets::UObjectClass = 0x20;
            Offsets::Super = 0x40;
            Offsets::Children = 0x58;
            Offsets::ChildProperties = 0x70;
            Offsets::PropertiesSize = 0x64;
            Offsets::Offset_Internal = 0x3C;
            Offsets::PropertyFlags = 0x58;
            Offsets::ElementSize = 0x60;
            Offsets::CastFlags = 0;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x24;
            Offsets::FieldMask = 0x6A;
            Offsets::ObjectItemObject = 0x0;
            Offsets::ObjectItemFlags = 0xC;
            Offsets::ObjectItemSerial = 0x8;
            Offsets::ObjectItemSize = 0x18;
            Offsets::ObjArrayObjects = 0x10;
            Offsets::ObjArrayNum = 0x0;
            Offsets::ObjArrayMax = 0x0;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorScheme = true;
            Crypto.bSwapXorScheme = true;
            Crypto.XorRorRotate = 0;
            Crypto.ObjectsRotate = 32;
            Crypto.ObjectsSubtract = 0xD131FE23579A8D3C;
            Crypto.ObjectRotate = 32;
            Crypto.ObjectSubtract = 0x7766B51B722E3894;
            Crypto.NumElementsXor = 0xF0672677;
            Crypto.MaxElementsXor = 0xF0672677;
            Crypto.IndexXor = 0x67D893DF;
            Crypto.FieldRotate = 32 | 0x80;
            Crypto.FieldSubtract = 0xF1893D4F5C1B0D00;
            Crypto.FieldClassRotate = 32;
            Crypto.FieldClassSubtract = 0x09FFF057DEDA64D8;
            Crypto.ElementSizeXor = 0x7853DEBF;
            Crypto.PropertyOffsetXor = 0xFEBF328F;
            Crypto.StructSizeXor = 0x770B0C53;
            Crypto.PropertyFlagsRotate = 32;
            Crypto.PropertyFlagsSubtract = 0x38F34C77CB147F38;
            Crypto.FNameIndexXor = 0xC402F7E7;
            return;
        }

        if (Offsets::FortniteCL == 39082670)
        {
            Offsets::UEnumNames = 0x40;
            Offsets::UObjectFlags = 0xC;
            Offsets::UObjectName = 0x8;
            Offsets::UObjectOuter = 0x20;
            Offsets::UObjectIndex = 0x18;
            Offsets::UObjectClass = 0x10;
            Offsets::Super = 0x40;
            Offsets::Children = 0x90;
            Offsets::ChildProperties = 0x88;
            Offsets::PropertiesSize = 0x5C;
            Offsets::Offset_Internal = 0x64;
            Offsets::PropertyFlags = 0x50;
            Offsets::ElementSize = 0x28;
            Offsets::CastFlags = 0xB0;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x24;
            Offsets::FieldMask = 0x6B;
            Offsets::ObjectItemObject = 0x0;
            Offsets::ObjectItemFlags = 0x14;
            Offsets::ObjectItemSerial = 0x10;
            Offsets::ObjectItemSize = 0x18;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0x8;
            Offsets::ObjArrayMax = 0x8;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorScheme = true;
            Crypto.bSwapXorScheme = true;
            Crypto.XorRorRotate = 8;
            Crypto.ObjectsRotate = 32;
            Crypto.ObjectsSubtract = 0xFC04F0C27427FB2C;
            Crypto.ObjectRotate = 32;
            Crypto.ObjectSubtract = 0x617A8CF6DC78C4D0;
            Crypto.NumElementsXor = 0x3C59D7CE;
            Crypto.MaxElementsXor = 0x3C59D7CE;
            Crypto.IndexXor = 0xF1BBDE48;
            Crypto.FieldRotate = 32 | 0x80;
            Crypto.FieldSubtract = 0x222573142CFCE8D6;
            Crypto.FieldClassRotate = 32;
            Crypto.FieldClassSubtract = 0x84F837007B0538D2;
            Crypto.ElementSizeXor = 0x593114D0;
            Crypto.PropertyOffsetXor = 0x3E55120A;
            Crypto.StructSizeXor = 0x5F7F52BA;
            Crypto.PropertyFlagsRotate = 32;
            Crypto.PropertyFlagsSubtract = 0x5D2BE96046696FB2;
            Crypto.CastFlagsRotate = 32;
            Crypto.CastFlagsSubtract = 0xE289AA742860A0B6;
            Crypto.FNameIndexXor = 0xD1E539C8;
            return;
        }

        if (Offsets::FortniteCL == 38773622)
        {
            Offsets::UEnumNames = 0x30;
            Offsets::UObjectFlags = 0xC;
            Offsets::UObjectName = 0x18;
            Offsets::UObjectOuter = 0x10;
            Offsets::UObjectIndex = 0x8;
            Offsets::UObjectClass = 0x20;
            Offsets::Super = 0x40;
            Offsets::Children = 0x88;
            Offsets::ChildProperties = 0x80;
            Offsets::PropertiesSize = 0x60;
            Offsets::Offset_Internal = 0x64;
            Offsets::PropertyFlags = 0x48;
            Offsets::ElementSize = 0x2C;
            Offsets::CastFlags = 0x1F0;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x18;
            Offsets::FFrame_Next = 0x18;
            Offsets::FField_Name = 0x20;
            Offsets::FieldMask = 0x6B;
            Offsets::ObjectItemObject = 0x10;
            Offsets::ObjectItemFlags = 0xC;
            Offsets::ObjectItemSerial = 0x0;
            Offsets::ObjectItemSize = 0x18;
            Offsets::ObjArrayObjects = 0x8;
            Offsets::ObjArrayNum = 0x0;
            Offsets::ObjArrayMax = 0x0;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorScheme = true;
            Crypto.XorRorRotate = 12;
            Crypto.ObjectsRotate = 62;
            Crypto.ObjectsSubtract = 0x25AEB213;
            Crypto.ObjectRotate = 10;
            Crypto.ObjectSubtract = 0x3FA6210F;
            Crypto.NumElementsXor = 0xC2A34FF9;
            Crypto.MaxElementsXor = 0xC2A34FF9;
            Crypto.IndexXor = 0x11A69E33;
            Crypto.FieldRotate = 0;
            Crypto.FieldSubtract = 0x1B6417FD;
            Crypto.FieldClassRotate = 44;
            Crypto.FieldClassSubtract = 0x3080EB19;
            Crypto.ElementSizeXor = 0x459AFD87;
            Crypto.PropertyOffsetXor = 0x240CD28B;
            Crypto.StructSizeXor = 0xACFC1D3F;
            Crypto.PropertyFlagsRotate = 0;
            Crypto.PropertyFlagsSubtract = 0xFAEAAC3D;
            Crypto.CastFlagsRotate = 36;
            Crypto.CastFlagsSubtract = 0x4C2ABDB1;
            Crypto.FNameIndexXor = 0xB1D979CD;
            return;
        }

        if (Offsets::FortniteCL == 38630093)
        {
            Offsets::UEnumNames = 0x48;
            Offsets::UObjectFlags = 0xC;
            Offsets::UObjectName = 0x18;
            Offsets::UObjectOuter = 0x20;
            Offsets::UObjectIndex = 0x8;
            Offsets::UObjectClass = 0x10;
            Offsets::Super = 0x40;
            Offsets::Children = 0x98;
            Offsets::ChildProperties = 0x90;
            Offsets::PropertiesSize = 0x60;
            Offsets::Offset_Internal = 0x3C;
            Offsets::PropertyFlags = 0x30;
            Offsets::ElementSize = 0x28;
            Offsets::CastFlags = 0x1E0;
            Offsets::FieldClass = 0x18;
            Offsets::FField_Next = 0x8;
            Offsets::FFrame_Next = 0x8;
            Offsets::FField_Name = 0x24;
            Offsets::FieldMask = 0x6B;
            Offsets::ObjectItemObject = 0x0;
            Offsets::ObjectItemFlags = 0xC;
            Offsets::ObjectItemSerial = 0x14;
            Offsets::ObjectItemSize = 0x18;
            Offsets::ObjArrayObjects = 0x4;
            Offsets::ObjArrayNum = 0x0;
            Offsets::ObjArrayMax = 0x0;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 0xF05509A2;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorNot = true;
            Crypto.ObjectsRotate = 14;
            Crypto.ObjectsSubtract = 0xC75D9A96;
            Crypto.ObjectRotate = 14;
            Crypto.ObjectSubtract = 0xABF6926E;
            Crypto.NumElementsXor = 0x1856562D;
            Crypto.MaxElementsXor = 0x1856562D;
            Crypto.IndexXor = 0xE7D235A9;
            Crypto.FieldRotate = 14 | 0x80;
            Crypto.FieldSubtract = 0xD16ED942;
            Crypto.FieldClassRotate = 14;
            Crypto.FieldClassSubtract = 0x8A209102;
            Crypto.ElementSizeXor = 0x5E85F015;
            Crypto.PropertyOffsetXor = 0x8392F311;
            Crypto.StructSizeXor = 0xC3BFCDB1;
            Crypto.PropertyFlagsRotate = 14;
            Crypto.PropertyFlagsSubtract = 0x4095E236;
            Crypto.CastFlagsRotate = 14;
            Crypto.CastFlagsSubtract = 0x97AF0B9E;
            return;
        }

        if (Offsets::FortniteCL == 38504598)
        {
            Offsets::UEnumNames = 0x50;
            Offsets::UObjectFlags = 0x18;
            Offsets::UObjectName = 0xC;
            Offsets::UObjectOuter = 0x20;
            Offsets::UObjectIndex = 0x8;
            Offsets::UObjectClass = 0x10;
            Offsets::Super = 0x40;
            Offsets::Children = 0x98;
            Offsets::ChildProperties = 0x78;
            Offsets::PropertiesSize = 0x58;
            Offsets::Offset_Internal = 0x64;
            Offsets::PropertyFlags = 0x50;
            Offsets::ElementSize = 0x28;
            Offsets::CastFlags = 0x128;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x20;
            Offsets::FieldMask = 0x6B;
            Offsets::ObjectItemObject = 0x0;
            Offsets::ObjectItemFlags = 0xC;
            Offsets::ObjectItemSerial = 0x14;
            Offsets::ObjectItemSize = 0x18;
            Offsets::ObjArrayObjects = 0x8;
            Offsets::ObjArrayNum = 0x0;
            Offsets::ObjArrayMax = 0x0;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 1;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorScheme = true;
            Crypto.XorRorRotate = 12;
            Crypto.ObjectsRotate = 18;
            Crypto.ObjectsSubtract = 0x1429647F;
            Crypto.ObjectRotate = 22;
            Crypto.ObjectSubtract = 0x3D404CB;
            Crypto.NumElementsXor = 0x1412BFFD;
            Crypto.MaxElementsXor = 0x1412BFFD;
            Crypto.IndexXor = 0xC2471FF;
            Crypto.FieldRotate = 40 | 0x80;
            Crypto.FieldSubtract = 0xA8553DC;
            Crypto.FieldClassRotate = 32;
            Crypto.FieldClassSubtract = 0xFD3E4DD;
            Crypto.ElementSizeXor = 0x80B537D;
            Crypto.PropertyOffsetXor = 0x8F54D6F;
            Crypto.StructSizeXor = 0xEE9EB5B;
            Crypto.PropertyFlagsRotate = 0;
            Crypto.PropertyFlagsSubtract = 0x8C077FD;
            Crypto.CastFlagsRotate = 40;
            Crypto.CastFlagsSubtract = 0x5C99DD1D;
            Crypto.FNameIndexXor = 0x691F1F9;
            return;
        }

        if (Offsets::FortniteCL == 38324112)
        {
            Offsets::UObjectFlags = 0x18;
            Offsets::UObjectName = 0xC;
            Offsets::UObjectOuter = 0x10;
            Offsets::UObjectIndex = 0x8;
            Offsets::UObjectClass = 0x20;
            Offsets::Super = 0x40;
            Offsets::Children = 0x48;
            Offsets::ChildProperties = 0x60;
            Offsets::PropertiesSize = 0x58;
            Offsets::Offset_Internal = 0x64;
            Offsets::PropertyFlags = 0x58;
            Offsets::ElementSize = 0x28;
            Offsets::CastFlags = 0x200;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x24;
            Offsets::FieldMask = 0x6B;
            Offsets::ObjectItemObject = 0x0;
            Offsets::ObjectItemFlags = 0xC;
            Offsets::ObjectItemSerial = 0x14;
            Offsets::ObjectItemSize = 0x18;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0x10;
            Offsets::ObjArrayMax = 0x10;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 0x5455B045;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.ObjectsRotate = 41;
            Crypto.ObjectsSubtract = 0x748DA3A;
            Crypto.ObjectRotate = 41;
            Crypto.ObjectSubtract = 0xA2FD6A3A;
            Crypto.NumElementsXor = 0xEF29D2BA;
            Crypto.MaxElementsXor = 0xEF29D2BA;
            Crypto.IndexXor = 0x2064853A;
            Crypto.FieldRotate = 41 | 0x80;
            Crypto.FieldSubtract = 0x27CE4B9;
            Crypto.FieldClassRotate = 41;
            Crypto.FieldClassSubtract = 0x4D15DABA;
            Crypto.ElementSizeXor = 0x23F13EBA;
            Crypto.PropertyOffsetXor = 0x26D58B3A;
            Crypto.StructSizeXor = 0x4A318E3A;
            Crypto.PropertyFlagsRotate = 41;
            Crypto.PropertyFlagsSubtract = 0x8134D9BA;
            Crypto.CastFlagsRotate = 41;
            Crypto.CastFlagsSubtract = 0x78E9E93A;
            return;
        }

        if (Offsets::FortniteCL == 39768313)
        {
            Offsets::UObjectName = 0x18;
            Offsets::UObjectIndex = 0xC;
            Offsets::UObjectFlags = 0x8;
            Offsets::Super = 0x40;
            Offsets::Children = 0x50;
            Offsets::ChildProperties = 0x60;
            Offsets::PropertiesSize = 0x58;
            Offsets::Offset_Internal = 0x3C;
            Offsets::PropertyFlags = 0x40;
            Offsets::ElementSize = 0x28;
            Offsets::CastFlags = 0xB0;
            Offsets::FieldClass = 0x8;
            Offsets::FField_Next = 0x18;
            Offsets::FFrame_Next = 0x18;
            Offsets::FField_Name = 0x20;
            Offsets::FieldMask = 0x69;
            Offsets::ObjectItemObject = 0x10;
            Offsets::ObjectItemFlags = 0xC;
            Offsets::ObjectItemSerial = 0x0;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0x14;
            Offsets::ObjArrayMax = 0x14;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 0x67E197C4;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorNot = true;
            Crypto.ObjectsRotate = 16;
            Crypto.ObjectsSubtract = 0x5DDC69C3;
            Crypto.ObjectRotate = 16;
            Crypto.ObjectSubtract = 0x19146D2D;
            Crypto.NumElementsXor = 0xAF7D9834;
            Crypto.MaxElementsXor = 0xAF7D9834;
            Crypto.IndexXor = 0x8E8B1601;
            Crypto.FieldRotate = 16 | 0x80;
            Crypto.FieldSubtract = 0x0452FFA6;
            Crypto.FieldClassRotate = 16;
            Crypto.FieldClassSubtract = 0xE5D84BF8;
            Crypto.ElementSizeXor = 0x618D730F;
            Crypto.PropertyOffsetXor = 0x5DECB73E;
            Crypto.StructSizeXor = 0x3FBDEB6A;
            Crypto.PropertyFlagsRotate = 16;
            Crypto.PropertyFlagsSubtract = 0x1B6647C5;
            Crypto.CastFlagsRotate = 16;
            Crypto.CastFlagsSubtract = 0x637C6636;
            return;
        }

        if (Offsets::FortniteCL == 38202817)
        {
            Offsets::UObjectName = 0x8;
            Offsets::UObjectIndex = 0xC;
            Offsets::UObjectFlags = 0x18;
            Offsets::Super = 0x40;
            Offsets::Children = 0x78;
            Offsets::ChildProperties = 0xA0;
            Offsets::PropertiesSize = 0x60;
            Offsets::Offset_Internal = 0x64;
            Offsets::PropertyFlags = 0x58;
            Offsets::ElementSize = 0x60;
            Offsets::CastFlags = 0xB8;
            Offsets::FieldClass = 0x18;
            Offsets::FField_Next = 0x10;
            Offsets::FFrame_Next = 0x10;
            Offsets::FField_Name = 0x20;
            Offsets::FieldMask = 0x68;
            Offsets::ObjectItemObject = 0x10;
            Offsets::ObjectItemFlags = 0x0;
            Offsets::ObjectItemSerial = 0x8;
            Offsets::ObjArrayObjects = 0x0;
            Offsets::ObjArrayNum = 0x14;
            Offsets::ObjArrayMax = 0x14;
            Offsets::ObjArrayNumChunks = -1;
            Offsets::FNameIndexKey = 0xFC4AD0A4;
            Offsets::bEncryptedObjectArray = true;
            Offsets::bIsAUsesSuper = true;

            Crypto.bXorRorNot = true;
            Crypto.ObjectsRotate = 16;
            Crypto.ObjectsSubtract = 0xE7F18B24;
            Crypto.ObjectRotate = 16;
            Crypto.ObjectSubtract = 0xD8BBB184;
            Crypto.NumElementsXor = 0x11624BDB;
            Crypto.MaxElementsXor = 0x11624BDB;
            Crypto.IndexXor = 0x96C04D3B;
            Crypto.FieldRotate = 16;
            Crypto.FieldSubtract = 0xAC0E7F64;
            Crypto.FieldClassRotate = 16;
            Crypto.FieldClassSubtract = 0x1B35B3A4;
            Crypto.ElementSizeXor = 0x82A69F9B;
            Crypto.PropertyOffsetXor = 0xE026103B;
            Crypto.StructSizeXor = 0xA42DD1DB;
            Crypto.PropertyFlagsRotate = 16;
            Crypto.PropertyFlagsSubtract = 0xBBAE5624;
            Crypto.CastFlagsRotate = 16;
            Crypto.CastFlagsSubtract = 0x6525D444;
            return;
        }

        if (Offsets::FortniteCL != 37770125)
            return;

        Offsets::UObjectName = 0x8;
        Offsets::UObjectFlags = 0xC;
        Offsets::UObjectIndex = 0x18;
        Offsets::ChildProperties = 0x48;
        Offsets::Children = 0x60;
        Offsets::PropertiesSize = 0x5C;
        Offsets::Offset_Internal = 0x64;
        Offsets::PropertyFlags = 0x40;
        Offsets::ElementSize = 0x2C;
        Offsets::CastFlags = 0xB0;
        Offsets::ObjectItemObject = 0x10;
        Offsets::ObjectItemFlags = 0x4;
        Offsets::ObjectItemSerial = 0x8;
        Offsets::FieldMask = 0x68;
        Offsets::bEncryptedObjectArray = true;
        Offsets::bIsAUsesSuper = true;

        Crypto.ObjectsRotate = 19;
        Crypto.ObjectsSubtract = 0x137B68A9;
        Crypto.ObjectRotate = 61;
        Crypto.ObjectSubtract = 0x0A2B4CE1;
        Crypto.NumElementsXor = 0xD44EA93A;
        Crypto.MaxElementsXor = 0x9214ED42;
        Crypto.NumChunksXor = 0x0DA17552;
        Crypto.MaxChunksXor = 0x4FDB314A;
        Crypto.IndexXor = 0xD8F6B71E;
        Crypto.FieldRotate = 56;
        Crypto.FieldSubtract = 0xD969BB85;
        Crypto.FieldClassRotate = 28;
        Crypto.FieldClassSubtract = 0x21B5D0B5;
        Crypto.ElementSizeXor = 0xE2F23D2E;
        Crypto.PropertyOffsetXor = 0x019039A6;
        Crypto.StructSizeXor = 0x8F40569A;
        Crypto.PropertyFlagsRotate = 56;
        Crypto.PropertyFlagsSubtract = 0x92323C85;
        Crypto.CastFlagsRotate = 14;
        Crypto.CastFlagsSubtract = 0x10E1364D;
    }

    inline bool ReadBuildStringFromImage(std::wstring& Out)
    {
        auto Base = (uint8_t*)GetModuleHandleW(nullptr);
        auto Nt = (IMAGE_NT_HEADERS*)(Base + ((IMAGE_DOS_HEADER*)Base)->e_lfanew);
        auto Section = IMAGE_FIRST_SECTION(Nt);
        static const char Needle[] = "++Fortnite+Release-";
        constexpr size_t NeedleLength = sizeof(Needle) - 1;

        for (int i = 0; i < Nt->FileHeader.NumberOfSections; i++, Section++)
        {
            if (memcmp(Section->Name, ".rdata", 6) != 0)
                continue;

            auto Start = Base + Section->VirtualAddress;
            auto End = Start + Section->Misc.VirtualSize;

            for (auto Hit = std::search(Start, End, Needle, Needle + NeedleLength); Hit != End; Hit = std::search(Hit + 1, End, Needle, Needle + NeedleLength))
            {
                auto Tail = (const char*)Hit + NeedleLength;
                std::string Rest(Tail, strnlen(Tail, (size_t)(End - (uint8_t*)Tail) < 32 ? (size_t)(End - (uint8_t*)Tail) : 32));
                auto ClPos = Rest.find("-CL-");
                if (ClPos == std::string::npos || ClPos == 0)
                    continue;

                auto Version = Rest.substr(0, ClPos);
                auto CL = Rest.substr(ClPos + 4);
                if (CL.empty() || CL.find_first_not_of("0123456789") != std::string::npos)
                    continue;

                auto FortniteVersion = std::stod(Version);
                if (FortniteVersion < 30.0)
                    return false;

                std::string Engine = FortniteVersion >= 33.0 ? "5.6.0" : "5.5.0";
                auto Build = Engine + "-" + CL + "+++Fortnite+Release-" + Version;
                Out.assign(Build.begin(), Build.end());
                return true;
            }
        }

        return false;
    }

    extern void UpdateNumElemsPerChunk();
    extern void InitializeProcessEventVft(uintptr_t);

    inline void Init()
    {
        FStringNoOps OutVar;

        auto GetEngineVersionMethod1 = Memcury::Scanner::FindPattern("40 53 48 83 EC 20 48 8B D9 E8 ? ? ? ? 48 8B C8 41 B8 04 ? ? ? 48 8B D3");
        if (!GetEngineVersionMethod1.Get())
            GetEngineVersionMethod1 =
                Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC ? 65 48 8B 04 25 ? ? ? ? 48 8B D9 B9 ? ? ? ? 48 8B 10 8B 04 11 39 05 ? ? ? ? 7E ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 83 3D ? ? ? ? ? 75 ? 48 "
                                              "8D 3D ? ? ? ? 48 8B CF E8 ? ? ? ? 48 8D 0D ? ? ? ? 48 89 3D ? ? ? ? E8 ? ? ? ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8B 0D ? ? ? ? 41 B8");

        std::wstring BuildString;

        if (auto GetEngineVersion = (FStringNoOps * (*)(FStringNoOps * _Out)) GetEngineVersionMethod1.Get())
        {
            GetEngineVersion(&OutVar);
            BuildString = OutVar.Data;
        }
        else
        {
            auto GetEngineVersionMethod2 = Memcury::Scanner::FindPattern("40 53 48 83 EC ? 33 C0 49 8B D8 48 39 42 ? 0F 95 C0 48 01 42 ? E8 ? ? ? ? 41 B8", false);

            if (GetEngineVersionMethod2.Get())
            {
                auto CopyOfMethod2 = GetEngineVersionMethod2;

                auto GetStorage = (void* (*)())GetEngineVersionMethod2.RelativeOffset(23).Get();
                auto GetEngineVersion2 = (void (*)(void*, FStringNoOps*, int))CopyOfMethod2.RelativeOffset(42).Get();

                GetEngineVersion2(GetStorage(), &OutVar, 4); // no idea why 4 but sure
                BuildString = OutVar.Data;
            }
            else if (!ReadBuildStringFromImage(BuildString))
                BuildString = L"0.0-0+++Fortnite+Release-0.0";
        }

        std::wstring EngineVersion = BuildString.substr(0, BuildString.find(L'-'));
        std::wstring FortniteCL = BuildString.substr(BuildString.find(L'-') + 1, BuildString.find(L'+') - BuildString.find(L'-') - 1);

        if (EngineVersion == L"4.26.1")
            EngineVersion = L"4.27.0";

        if (EngineVersion.find_first_of(L'.') != EngineVersion.find_last_of(L'.'))
            EngineVersion.erase(EngineVersion.rfind(L'.'));

        auto FortniteCLNum = std::stoull(FortniteCL);
        Offsets::FortniteCL = FortniteCLNum;

        VersionInfo.EngineVersion = std::stod(EngineVersion);
        // these builds were just called "Cert"
        if (FortniteCLNum < 3901517)
        {
            switch (FortniteCLNum)
            {
            case 3668626:
                VersionInfo.FortniteVersion = 1.64;
                break;
            case 3681159:
                VersionInfo.FortniteVersion = 1.7;
                break;
            case 3700114:
                VersionInfo.FortniteVersion = 1.72;
                break;
            case 3724489:
                VersionInfo.FortniteVersion = 1.8;
                break;
            case 3729133:
                VersionInfo.FortniteVersion = 1.81;
                break;
            case 3741772:
                VersionInfo.FortniteVersion = 1.82;
                break;
            case 3757339:
                VersionInfo.FortniteVersion = 1.9;
                break;
            case 3775276:
                VersionInfo.FortniteVersion = 1.91;
                break;
            case 3790078:
                VersionInfo.FortniteVersion = 1.10;
                break;
            case 3807424:
                VersionInfo.FortniteVersion = 1.11;
                break;
            case 3825894:
                VersionInfo.FortniteVersion = 2.1;
                break;
            case 3841827:
                VersionInfo.FortniteVersion = 2.2;
                break;
            case 3847564:
                VersionInfo.FortniteVersion = 2.3;
                break;
            case 3858292:
                VersionInfo.FortniteVersion = 2.4;
                break;
            case 3870737:
                VersionInfo.FortniteVersion = 2.42;
                break;
            case 3889387:
                VersionInfo.FortniteVersion = 2.5;
                break;
            }
        }
        else
            VersionInfo.FortniteVersion = std::stod(BuildString.substr(BuildString.rfind(L'-') + 1));

        bUE51 = VersionInfo.FortniteVersion >= 24.00;

        Offsets::Realloc = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC ? 48 8B F1 41 8B D8 48 8B 0D ? ? ? ?", false).Get();
        if (!Offsets::Realloc && VersionInfo.FortniteVersion >= 32.00)
            Offsets::Realloc = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 4A 83 C4 E0 48 8B F1 41 8B D8 48", false).Get();

        auto SRef = Memcury::Scanner::FindStringRef("ForwardShadingQuality_");
        constexpr std::array<const char*, 5> sigs = { "48 8D ? ? 48 8D ? ? E8", "48 8D ? ? ? 48 8D ? ? E8", "48 8D ? ? 49 8B ? E8", "48 8D ? ? ? 49 8B ? E8", "48 8D ? ? 48 8B ? E8" };

        for (auto& sig : sigs)
        {
            auto Scanner = SRef;
            Scanner.ScanFor(sig, true, 0, 1, VersionInfo.EngineVersion == 5.0 || VersionInfo.EngineVersion == 5.1 ? 0x100 : 0x50);

            if (Scanner.Get() != SRef.Get())
            {
                auto p2b = Memcury::ASM::pattern2bytes(sig);

                Offsets::AppendString = Scanner.RelativeOffset((uint32_t)p2b.size()).Get();
                break;
            }
        }

        if (!Offsets::AppendString || VersionInfo.EngineVersion > 5.3) // i dk what ver they inlined it on
        {
            Offsets::ToString = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? "
                                                              "? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 ED 48 8B FA 4C 89 2A")
                                    .Get();

            if (!Offsets::ToString)
                Offsets::ToString =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 33 ED 48 8B FA 48 89 2A 48 89 6A ? 8B 19", false).Get();

            if (!Offsets::ToString && VersionInfo.FortniteVersion >= 32.00)
                Offsets::ToString = Memcury::Scanner::FindPattern("48 89 5C 24 10 48 89 6C 24 20 56 57 41 56 4A 83 C4 E0 48 8B EA 48", false).Get();

            if (!Offsets::ToString)
                Offsets::ToString = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? B8 ? ? ? ? E8 ? ? ? ? 48 2B E0 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 ? 48 8B FA 4C 89 ? 4C 89 ? 08 8B 19", false).Get();

            if (!Offsets::ToString)
                Offsets::ToString = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 ? 48 8B FA 4C 89 ? 4C 89 ? 08 8B 19", false).Get();
        }

        uintptr_t addr = 0;

        if (VersionInfo.FortniteVersion < 14.00)
            addr = Memcury::Scanner::FindStringRef(L"AccessNoneNoContext").ScanFor({ 0x40, 0x55 }, true, 0, 1, 2000).Get();
        else if (floor(VersionInfo.FortniteVersion) == 27)
            addr = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 ? 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 45 33 E4 4C 89 45 ? 4D 8B F8").Get();
        else if (VersionInfo.EngineVersion == 5.2 || (std::floor(VersionInfo.FortniteVersion) == 24 && VersionInfo.FortniteVersion >= 24.30))
            addr = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 ? 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 45 33 F6").Get();
        else if (VersionInfo.FortniteVersion >= 23.00)
        {
            addr = Memcury::Scanner::FindPattern("48 85 C9 0F 85 ? ? ? ? F7 87 ? ? ? ? ? ? ? ? ? 8B ?", false).ScanFor({ 0x40, 0x55 }, false).Get();
            if (!addr)
                addr = Memcury::Scanner::FindPattern("41 FF 92 ? ? ? ? E9 ? ? ? ? 49 8B C8", false).ScanFor({ 0x40, 0x55 }, false).Get();
            if (!addr && VersionInfo.FortniteVersion >= 32.00)
                addr = Memcury::Scanner::FindPattern("42 55 56 57 43 54 41 55 41 56 41 57 48 81 C4 00", false).Get();
        }
        else
            addr = Memcury::Scanner::FindStringRef(L"UMeshNetworkComponent::ProcessEvent: Invalid mesh network node type: %s", true, 0, VersionInfo.FortniteVersion >= 19.00)
                       .ScanFor({ 0xE8 }, true, VersionInfo.FortniteVersion < 19.00 ? 1 : 3, VersionInfo.FortniteVersion == 15.50 ? 7 : 0, 2000)
                       .RelativeOffset(1)
                       .Get();

        if (VersionInfo.EngineVersion >= 4.21)
        {
            if (VersionInfo.FortniteVersion <= 6.01)
                UpdateNumElemsPerChunk();

            Offsets::GObjectsChunked =
                Memcury::Scanner::FindPattern(VersionInfo.FortniteVersion <= 6.02 ? "48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1" : "48 8B 05 ? ? ? ? 48 8B 0C C8 48 8B 04 D1", VersionInfo.FortniteVersion < 32.00).RelativeOffset(3).Get();

            if (!Offsets::GObjectsChunked && VersionInfo.FortniteVersion >= 32.00)
            {
                auto EncryptedObjects = Memcury::Scanner::FindPattern("4E 8B 0D ? ? ? ? 46 8B C1 49 C1 C9 13 4B C1 E8 10 0F B7 C9 48 8D 14 49", false);
                if (EncryptedObjects.Get())
                    Offsets::GObjectsChunked = EncryptedObjects.RelativeOffset(3).Get() - 0x18;
            }
        }
        else
        {
            auto Addr = Memcury::Scanner::FindPattern("48 8B 05 ? ? ? ? 48 8D 14 C8 EB 03 49 8B D6 8B 42 08 C1 E8 1D A8 01 0F 85 ? ? ? ? F7 86 ? ? ? ? ? ? ? ?", false);
            if (!Addr.Get())
                Addr = Memcury::Scanner::FindPattern("48 8B 05 ? ? ? ? 48 8D 1C C8 81 4B ? ? ? ? ? 49 63 76 30", false);

            Offsets::GObjectsUnchunked = Addr.RelativeOffset(3).Get();
        }

        Offsets::Step = Memcury::Scanner::FindPattern("48 8B 41 20 4C 8B D2 48 8B D1 44 0F B6 08 48 FF").Get();
        if (!Offsets::Step)
            Offsets::Step = Memcury::Scanner::FindPattern("48 8B 41 ? 4C 8B DA 44 0F B6 08").Get();
        if (!Offsets::Step)
            Offsets::Step = Memcury::Scanner::FindPattern("48 8B 41 20 4C 8B DA 48 8B D1 44 0F B6 08 4C 8D 50 01").Get();

        if (VersionInfo.EngineVersion >= 5.4 || VersionInfo.EngineVersion == 5.2)
        {
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("41 8B 40 ? 4D 8B C8 48 0F BA E0", VersionInfo.FortniteVersion < 32.00).Get();
            if (!Offsets::StepExplicitProperty && VersionInfo.FortniteVersion >= 32.00)
                Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("49 8B 40 40 4D 8B C8 48 C1 C8 38 48 2D 85", false).Get();
        }
        else if (VersionInfo.EngineVersion == 5.3)
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 54 41 56 41 57 48 83 EC ? 41 8B 40 ? 49 8B D8 48 8B F2").Get();
        else if (VersionInfo.FortniteVersion >= 20.20)
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 41 8B 40 ? 49 8B D8 48 8B F2").Get();
        else
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("41 8B 40 ? 4D 8B C8").Get();

        if (VersionInfo.EngineVersion <= 4.21)
            Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 33 FF 48 8B DA 48 8B F1 48").Get();
        else
        {
            Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 33 DB 48 8B FA 48 8B F1 48 85 D2 0F 84 ? ? ? ? 8B 82 ? ? ? ? C1 E8").Get();

            if (!Offsets::GetInterfaceAddress)
            {
                Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 33 DB 48 8B FA 48 8B F1 48 85 D2 74 ? F7 82").Get();

                if (!Offsets::GetInterfaceAddress)
                {
                    Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 33 DB 48 8B FA 48 8B F1 48 85 D2 0F 84 ? ? ? ? F7 82").Get();

                    if (!Offsets::GetInterfaceAddress)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 33 DB 48 8B FA 48 8B E9").Get();

                    if (!Offsets::GetInterfaceAddress)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B ? 49 89 73 ? 57 48 83 EC ? 33 DB 48 8B FA 48 8B F1").Get();

                    if (!Offsets::GetInterfaceAddress)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 81 EC ? ? ? ? 33 DB 48 8B FA", VersionInfo.FortniteVersion < 32.00).Get();

                    if (!Offsets::GetInterfaceAddress && VersionInfo.FortniteVersion >= 32.00)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 4A 83 C4 E0 33 DB 48 85", false).Get();
                }
            }
        }

        if (VersionInfo.EngineVersion >= 5.3)
        {
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E9 48 8D 4D").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E9").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 83 FA FF", VersionInfo.FortniteVersion < 32.00).Get();

            if (!Offsets::StaticFindObject && VersionInfo.FortniteVersion >= 32.00)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 18 55 56 57 43 54 43 55 43 56 41 57 48 8D AC 24 70 FC", false).Get();
        }
        else if (VersionInfo.EngineVersion == 5.2)
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8B EC 48 83 EC ? 33 DB 4C 8B F9").Get();
        else if (VersionInfo.EngineVersion >= 5.1)
        {
            Offsets::StaticFindObject =
                Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 33 F6 4C 8B E1 48 83 CB", false).Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8B EC 48 83 EC 60 33 DB 4C 8B F1 48 8D 4D E8 41 8A F1", false).Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8B EC 48 83 EC 60 33 DB 4C 8B F9 48 8D 4D E8 45").Get();
        }
        else if (VersionInfo.EngineVersion == 5.0)
        {
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 "
                                                                      "85 ? ? ? ? 45 33 F6 4C 8B E1 45 0F B6 E9 49 8B F8 41 8B C6",
                                                                      false)
                                            .Get();

            if (!Offsets::StaticFindObject)
            {
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 4C 89 64 24 ? 55 41 55 41 57 48 8B EC 48 83 EC 60 45 8A E1 4C 8B E9 48 83 FA").Get();

                if (!Offsets::StaticFindObject)
                {
                    Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 4C 89 64 24 ? 55 41 55 41 57 48 8B EC 48 83 EC 50 4C 8B E9").Get();

                    if (!Offsets::StaticFindObject)
                        Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 7C 24 ? 4C 89 64 24 ? 55 41 56 41 57 48 8B EC 48 83 EC 60 33 FF 4C 8B E1 48 8D 4D E8 45 8A").Get();

                    if (!Offsets::StaticFindObject)
                        Offsets::StaticFindObject =
                            Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 33 F6 4C 8B E1 48 83 CB").Get();
                }
            }
        }
        else if (VersionInfo.EngineVersion >= 4.27)
        {
            if (floor(VersionInfo.FortniteVersion) == 18)
                Offsets::StaticFindObject =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 45 33 ED 45 8A F9 44 38 2D ? ? ? ? 49 8B F8 48 8B").Get();
            else if (VersionInfo.FortniteVersion == 16.50)
                Offsets::StaticFindObject =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 45 33 ED 45 8A F9 44 38 2D ? ? ? ? 49 8B F8 48 8B F2 4C 8B E1").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("40 55 53 57 41 54 41 55 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85").Get();
        }
        else if (VersionInfo.EngineVersion == 4.16)
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("4C 8B DC 57 48 81 EC ? ? ? ? 80 3D ? ? ? ? ? 49 89 6B F0 49 89 73 E8").Get();
        else if (VersionInfo.EngineVersion == 4.19)
        {
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54 41 56 41 57 48 8B EC 48 83 EC 60 80 3D ? ? ? ? ? 45 0F B6 F1 49 8B F8").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B 08 49 89 6B 18 49 89 73 20 57 41 56 41 57 48 83 EC 60 80 3D").Get();
        }
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"Illegal call to StaticFindObject() while serializing object data!", false, 1).Get();

            for (int i = 0; sRef && i < 1000; i++)
            {
                auto Ptr = (uint8_t*)(sRef - i);

                if (*Ptr == 0x48 && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x5C)
                {
                    Offsets::StaticFindObject = uint64_t(Ptr);
                    break;
                }
            }
        }

        if (VersionInfo.EngineVersion >= 5.4)
        {
            Offsets::StaticLoadObject =
                Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 8B 85 ? ? ? ? 33 FF 8B 35").Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject =
                    Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? B8 ? ? ? ? E8 ? ? ? ? 48 2B E0 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 8B 85").Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject =
                    Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 33 FF 48 8B B5").Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 FF 4C 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 E4 4C 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 FF 48 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 "
                                                                          "85 ? ? ? ? 48 8B 85 ? ? ? ? 33 FF 4C 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 ED 44 8B BD ? ? ? ? 49 8B D8",
                                                                          VersionInfo.FortniteVersion < 32.00)
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 ED 44 8B BD ? ? ? ? 49 8B F0",
                                                                          false)
                                                .Get();

            if (!Offsets::StaticLoadObject && VersionInfo.FortniteVersion >= 32.00)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("42 55 53 56 57 43 54 41 55 41 56 43 57 48 8D AC 24 58 FB", false).Get();
        }
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"STAT_LoadObject", false).Get();

            if (!sRef)
            {
                auto sRef2 = Memcury::Scanner::FindStringRef(L"Calling StaticLoadObject during PostLoad may result in hitches during streaming.");

                if (!sRef2.Get())
                    sRef2 = Memcury::Scanner::FindStringRef(L"Calling StaticLoadObject(\"%s\", \"%s\", \"%s\") during PostLoad of %s is illegal and will crash in a cooked runtime", 0, false,
                                                            VersionInfo.FortniteVersion >= 19);

                Offsets::StaticLoadObject = sRef2.ScanFor({ 0x40, 0x55 }, false).Get();
            }
            else
            {
                for (int i = 0; sRef && i < 400; i++)
                {
                    if (*(uint8_t*)(sRef - i) == 0x4C && *(uint8_t*)(sRef - i + 1) == 0x89 && *(uint8_t*)(sRef - i + 2) == 0x4C)
                    {
                        Offsets::StaticLoadObject = sRef - i;
                        break;
                    }
                    else if (*(uint8_t*)(sRef - i) == 0x48 && *(uint8_t*)(sRef - i + 1) == 0x8B && *(uint8_t*)(sRef - i + 2) == 0xC4)
                    {
                        Offsets::StaticLoadObject = sRef - i;
                        break;
                    }
                }
            }
        }

        Offsets::Offset_Internal = VersionInfo.FortniteVersion >= 12.10 && VersionInfo.FortniteVersion < 20 ? 0x4c : (VersionInfo.FortniteVersion >= 24.30 ? 0x3c : 0x44);
        Offsets::PropertyFlags = Offsets::Offset_Internal - 0xc;
        Offsets::ElementSize = Offsets::Offset_Internal - 0x10;
        Offsets::PropertiesSize = VersionInfo.FortniteVersion >= 12.10 ? 0x58 : (VersionInfo.EngineVersion >= 4.22 ? 0x50 : 0x40);
        Offsets::Super = VersionInfo.EngineVersion >= 4.22 ? 0x40 : 0x30;
        Offsets::FieldMask = VersionInfo.FortniteVersion >= 24.30 ? 0x6b : (VersionInfo.FortniteVersion >= 12.10 && VersionInfo.FortniteVersion < 20 ? 0x7b : 0x73);
        Offsets::Children = VersionInfo.EngineVersion >= 4.22 ? 0x48 : 0x38;
        Offsets::FField_Next = VersionInfo.FortniteVersion >= 24.30 ? 0x18 : 0x20;
        Offsets::FField_Name = VersionInfo.FortniteVersion >= 24.30 ? 0x20 : 0x28;
        Offsets::FFrame_PropertyChainForCompiledIn = VersionInfo.FortniteVersion >= 20.20 ? 0x88 : 0x80;
        Offsets::FFrame_CurrentNativeFunction = VersionInfo.FortniteVersion >= 20.20 ? 0x90 : 0x88;
        Offsets::FFrame_Next = VersionInfo.FortniteVersion >= 24.30 ? 0x18 : (VersionInfo.FortniteVersion >= 12.10 ? 0x20 : 0x28);
        ApplyEncryptedBuildLayout();

        if (VersionInfo.EngineVersion < 4.22)
            Offsets::ExecFunction = 0xB0;
        else if (VersionInfo.EngineVersion >= 4.22 && VersionInfo.EngineVersion < 4.25)
            Offsets::ExecFunction = 0xC0;
        else if (VersionInfo.FortniteVersion >= 12.00 && VersionInfo.FortniteVersion < 12.10)
            Offsets::ExecFunction = 0xC8;
        else if (VersionInfo.FortniteVersion >= 12.10 && VersionInfo.FortniteVersion <= 12.61)
            Offsets::ExecFunction = 0xF0;
        else
            Offsets::ExecFunction = 0xD8;

        auto StringRef = Memcury::Scanner::FindStringRef(L"ClientIgnoreLookInput", true).Get();

        if (StringRef)
        {
            for (int i = 0; StringRef && i < 1000; i++)
            {
                auto Ptr = (uint8_t*)(StringRef + i);

                if (*Ptr == 0x48 && *(Ptr + 1) == 0x8D && (*(Ptr + 7) == 0xE9 || *(Ptr + 7) == 0xE8))
                {
                    Offsets::FNameConstructor = Memcury::Scanner(Ptr + 7).RelativeOffset(1).Get();
                    break;
                }
            }
        }

        if (VersionInfo.EngineVersion >= 4.27)
        {
            auto stat = Memcury::Scanner::FindStringRef(L"STAT_SpawnActorTime").Get();

            for (int i = 0; stat && i < 0x1000; i++)
            {
                if (*(uint8_t*)(stat - i) == 0x40 && *(uint8_t*)(stat - i + 1) == 0x55)
                {
                    Offsets::SpawnActor = stat - i;
                    break;
                }
                else if (*(uint8_t*)(stat - i) == 0x48 && *(uint8_t*)(stat - i + 1) == 0x8B && *(uint8_t*)(stat - i + 2) == 0xC4)
                {
                    Offsets::SpawnActor = stat - i;
                    break;
                }
            }
        }
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"SpawnActor failed because no class was specified");

            if (VersionInfo.FortniteVersion <= 3.3)
                Offsets::SpawnActor = sRef.ScanFor({ 0x40, 0x55 }, false, 0, 1, 3000).Get();
            else
                Offsets::SpawnActor = sRef.ScanFor({ 0x4C, 0x8B, 0xDC }, false, 0, 1, 3000).Get();
        }

        if (Offsets::Is3300() && !Offsets::Is3310())
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + Offsets::Cl3300(0x535C3DC);
            Offsets::AppendString = Base + Offsets::Cl3300(0x15D6C4C);
            Offsets::ToString = Base + Offsets::Cl3300(0x15D6C4C);
            addr = Base + Offsets::Cl3300(0x1870C8C);
            Offsets::GObjectsChunked = Base + Offsets::Cl3300(0x136F9E40);
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + Offsets::Cl3300(0x1A023B8);
            Offsets::StepExplicitProperty = Base + Offsets::Cl3300(0x18CB344);
            Offsets::GetInterfaceAddress = Base + Offsets::Cl3300(0x1788D50);
            Offsets::StaticFindObject = Base + Offsets::Cl3300(0x17FEE00);
            Offsets::StaticLoadObject = Base + Offsets::Cl3300(0x1AA1F70);
            Offsets::FNameConstructor = Base + Offsets::Cl3300(0x15D7238);
            Offsets::SpawnActor = Base + Offsets::Cl3300(0x1F8A940);
        }

        if (Offsets::FortniteCL == 38630093)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x65C1C50;
            Offsets::AppendString = Base + 0x22BAC10;
            Offsets::ToString = Base + 0x22BAC10;
            addr = Base + 0x21A42F8;
            Offsets::GObjectsChunked = Base + 0x170AFEDC;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x24260CC;
            Offsets::StepExplicitProperty = Base + 0x242918C;
            Offsets::GetInterfaceAddress = Base + 0x21CC3E0;
            Offsets::StaticFindObject = Base + 0x267F424;
            Offsets::StaticLoadObject = Base + 0x240E8E0;
            Offsets::FNameConstructor = Base + 0x22BB9D4;
            Offsets::SpawnActor = Base + 0x24C8950;
        }

        if (Offsets::FortniteCL == 40965447)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x6C75854;
            Offsets::AppendString = Base + 0x2845D1C;
            Offsets::ToString = Base + 0x2845D1C;
            addr = Base + 0x27E2C80;
            Offsets::GObjectsChunked = Base + 0x176F1DC8;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x2A5C4D0;
            Offsets::StepExplicitProperty = Base + 0x2A17AB0;
            Offsets::GetInterfaceAddress = Base + 0x27E2740;
            Offsets::StaticFindObject = Base + 0x29A40BC;
            Offsets::StaticLoadObject = Base + 0x3972658;
            Offsets::FNameConstructor = Base + 0x2846178;
            Offsets::SpawnActor = Base + 0x344FF74;
        }

        if (Offsets::FortniteCL == 40567068)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x6671B78;
            Offsets::AppendString = Base + 0x211B66C;
            Offsets::ToString = Base + 0x211B66C;
            addr = Base + 0x222F2C0;
            Offsets::GObjectsChunked = Base + 0x171229C0;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x2282DF4;
            Offsets::StepExplicitProperty = Base + 0x2284B80;
            Offsets::GetInterfaceAddress = Base + 0x2230E50;
            Offsets::StaticFindObject = Base + 0x206D1F0;
            Offsets::StaticLoadObject = Base + 0x314D588;
            Offsets::FNameConstructor = Base + 0x211BC54;
            Offsets::SpawnActor = Base + 0x2FA977C;
        }

        if (Offsets::FortniteCL == 40085084)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x6ADC15C;
            Offsets::AppendString = Base + 0x25913FC;
            Offsets::ToString = Base + 0x25913FC;
            addr = Base + 0x25AE34C;
            Offsets::GObjectsChunked = Base + 0x1747DAF0;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x27FD894;
            Offsets::StepExplicitProperty = Base + 0x2699680;
            Offsets::GetInterfaceAddress = Base + 0x258F060;
            Offsets::StaticFindObject = Base + 0x2EC0224;
            Offsets::StaticLoadObject = Base + 0x3852188;
            Offsets::FNameConstructor = Base + 0x259191C;
            Offsets::SpawnActor = Base + 0x393B9C8;
        }

        if (Offsets::FortniteCL == 39082670)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x6243108;
            Offsets::AppendString = Base + 0x1F0E3C4;
            Offsets::ToString = Base + 0x1F0E3C4;
            addr = Base + 0x21FB80C;
            Offsets::GObjectsChunked = Base + 0x16810738;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x26CB4B8;
            Offsets::StepExplicitProperty = Base + 0x27882EC;
            Offsets::GetInterfaceAddress = Base + 0x20D9FE0;
            Offsets::StaticFindObject = Base + 0x2165B14;
            Offsets::StaticLoadObject = Base + 0x384A870;
            Offsets::FNameConstructor = Base + 0x1F0EB88;
            Offsets::SpawnActor = Base + 0x2E15BC8;
        }

        if (Offsets::FortniteCL == 38773622)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x61B82EC;
            Offsets::AppendString = Base + 0x20E5C28;
            Offsets::ToString = Base + 0x20E5C28;
            addr = Base + 0x23B3394;
            Offsets::GObjectsChunked = Base + 0x169AC258;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x1FB6B88;
            Offsets::StepExplicitProperty = Base + 0x1FB9F2C;
            Offsets::GetInterfaceAddress = Base + 0x1DB9A08;
            Offsets::StaticFindObject = Base + 0x20A0E4C;
            Offsets::StaticLoadObject = Base + 0x2E555E4;
            Offsets::FNameConstructor = Base + 0x20E6A2C;
            Offsets::SpawnActor = Base + 0x2DF18AC;
        }

        if (Offsets::FortniteCL == 38202817)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x521CFCC;
            Offsets::AppendString = Base + 0x175D6E0;
            Offsets::ToString = Base + 0x175D6E0;
            addr = Base + 0x1655C14;
            Offsets::GObjectsChunked = Base + 0x12EAF270;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x160F4E4;
            Offsets::StepExplicitProperty = Base + 0x1B5C108;
            Offsets::GetInterfaceAddress = Base + 0x16574E4;
            Offsets::StaticFindObject = Base + 0x1A2CAB8;
            Offsets::StaticLoadObject = Base + 0x1CB5254;
            Offsets::FNameConstructor = Base + 0x175DD98;
            Offsets::SpawnActor = Base + 0x1B54FA8;
        }

        if (Offsets::FortniteCL == 39768313)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x60E8798;
            Offsets::AppendString = Base + 0x1E6DB78;
            Offsets::ToString = Base + 0x1E6DB78;
            addr = Base + 0x1EE6470;
            Offsets::GObjectsChunked = Base + 0x1631EC38;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x23D6B68;
            Offsets::StepExplicitProperty = Base + 0x1DC20E0;
            Offsets::GetInterfaceAddress = Base + 0x1EE5A2C;
            Offsets::StaticFindObject = Base + 0x200C490;
            Offsets::StaticLoadObject = Base + 0x305B9FC;
            Offsets::FNameConstructor = Base + 0x1E6E40C;
            Offsets::SpawnActor = Base + 0x2AF7B50;
        }

        if (Offsets::FortniteCL == 41588354)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x65869E8;
            Offsets::AppendString = Base + 0x203FB94;
            Offsets::ToString = Base + 0x203FB94;
            addr = Base + 0x2080324;
            Offsets::GObjectsChunked = Base + 0x16D7D6D0;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x21581B4;
            Offsets::StepExplicitProperty = Base + 0x27B89E4;
            Offsets::GetInterfaceAddress = Base + 0x2155AD4;
            Offsets::StaticFindObject = Base + 0x232218C;
            Offsets::StaticLoadObject = Base + 0x2F307C0;
            Offsets::FNameConstructor = Base + 0x203FF40;
            Offsets::SpawnActor = Base + 0x31A1CB0;
        }

        if (Offsets::FortniteCL == 41753727)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x6C2E6C4;
            Offsets::AppendString = Base + 0x2698AB4;
            Offsets::ToString = Base + 0x2698AB4;
            addr = Base + 0x2963210;
            Offsets::GObjectsChunked = Base + 0x178025B8;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x28A91B4;
            Offsets::StepExplicitProperty = Base + 0x25DC720;
            Offsets::GetInterfaceAddress = Base + 0x28A8158;
            Offsets::StaticFindObject = Base + 0x282B660;
            Offsets::StaticLoadObject = Base + 0x2DA3B98;
            Offsets::FNameConstructor = Base + 0x26990B0;
            Offsets::SpawnActor = Base + 0x366F7C8;
        }

        printf("[Boron][Init] EngineVersion=%.2f FortniteVersion=%.2f\n", VersionInfo.EngineVersion, VersionInfo.FortniteVersion);
        auto BoronChk = [](const char* Name, uint64_t Val)
        {
            printf("[Boron][Init] %-22s %s  (0x%llx)\n", Name, Val ? "OK      " : "FAIL <<<", (unsigned long long)Val);
        };
        BoronChk("Realloc", Offsets::Realloc);
        BoronChk("AppendString", Offsets::AppendString);
        BoronChk("ToString", Offsets::ToString);
        BoronChk("ProcessEvent(addr)", (uint64_t)addr);
        BoronChk("GObjectsChunked", Offsets::GObjectsChunked);
        BoronChk("GObjectsUnchunked", Offsets::GObjectsUnchunked);
        BoronChk("Step", Offsets::Step);
        BoronChk("StepExplicitProperty", Offsets::StepExplicitProperty);
        BoronChk("GetInterfaceAddress", Offsets::GetInterfaceAddress);
        BoronChk("StaticFindObject", Offsets::StaticFindObject);
        BoronChk("StaticLoadObject", Offsets::StaticLoadObject);
        BoronChk("FNameConstructor", Offsets::FNameConstructor);
        BoronChk("SpawnActor", Offsets::SpawnActor);

        InitializeProcessEventVft(addr);
    }
} // namespace SDK
