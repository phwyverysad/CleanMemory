<div align="center">

# CleanMemory

**โปรแกรมล้างหน่วยความจำ (RAM) ขนาดพกพาสำหรับ Windows สั่งการล้างหน่วยความจำระดับ Kernel 8 ส่วนในคลิกเดียว พร้อมแจ้งเตือนมุมขวาล่าง**

[![Platform](https://img.shields.io/badge/Platform-Windows%207%20%7C%208%20%7C%208.1%20%7C%2010%20%7C%2011-0078D6?style=flat-square&logo=windows&logoColor=white)](https://github.com/phwyverysad/CleanMemory)
[![Language](https://img.shields.io/badge/Language-C%20%28Win32%20%2F%20NTDLL%29-00599C?style=flat-square&logo=c&logoColor=white)](https://en.wikipedia.org/wiki/C_(programming_language))
[![License](https://img.shields.io/badge/License-MIT-green.svg?style=flat-square)](LICENSE)
[![Download](https://img.shields.io/badge/Download-CleanMemory.exe-brightgreen?style=flat-square)](https://github.com/phwyverysad/CleanMemory/releases)

</div>

---

## ฟีเจอร์หลัก (Features)
* **ล้างหน่วยความจำทันที (Instant Execution)**: รันแล้วเคลียร์หน่วยความจำระดับ Kernel ทันทีโดยไม่ต้องรอกดปุ่มใดๆ
* **สิทธิ์ระดับสูงสุด (Administrator Enforced)**: ฝัง UAC Application Manifest เพื่อขอสิทธิ์ Admin ในการจัดการ Native Kernel Memory
* **แจ้งเตือนกระชับที่มุมขวาล่าง (Taskbar Notification)**: แสดงแถบแจ้งเตือนที่มุมขวาล่าง แจ้งขนาด RAM ที่คืนได้และ RAM คงเหลือ
* **โหมดเงียบสำหรับสคริปต์ (Silent CLI Mode)**: รองรับคำสั่ง `-silent` สำหรับใช้งานร่วมกับ Task Scheduler หรือ Batch Script
* **ไฟล์เดียวจบ ไร้ Dependencies (Zero Dependencies)**: พกพาไปใช้งานได้ทุกเครื่องทันที ไม่ต้องติดตั้งหรือพึ่งพา Runtime ภายนอก

---

## ส่วนของหน่วยความจำที่จัดการ (Memory Regions Cleaned)
| ลำดับ | รายการหน่วยความจำ | API ที่ใช้ | คำอธิบาย |
| :--- | :--- | :--- | :--- |
| 1 | **Working Set** | `MemoryEmptyWorkingSets` | ล้างชุดการทำงานของกระบวนการทั้งหมดในระบบเพื่อคืน RAM ทันที |
| 2 | **System File Cache** | `SystemFileCacheInformationEx` | ล้างและตัดทอนแคชไฟล์ของระบบปฏิบัติการ Windows |
| 3 | **Modified Page List** | `MemoryFlushModifiedList` | ฟลัชและเขียนเพจหน่วยความจำที่แก้ไขลงดิสก์แล้วเคลียร์ RAM |
| 4 | **Standby List** | `MemoryPurgeStandbyList` | ล้างแคชสแตนด์บายทั้งหมดทุกระดับความสำคัญ |
| 5 | **Standby List (Priority 0)** | `MemoryPurgeLowPriorityStandbyList` | ล้างเฉพาะแคชสแตนด์บายที่มีความสำคัญต่ำสุด |
| 6 | **Modified File Cache** | `\Device\MountPointManager` | ฟลัชและล้างแคชไฟล์วอลุ่มดิสก์ทั้งหมดของระบบ |
| 7 | **Registry Cache** | `SystemRegistryReconciliationInformation` | จัดระเบียบและล้างแคช Registry (Windows 8.1+) |
| 8 | **Combine Memory Lists** | `SystemCombinePhysicalMemoryInformation` | รวมเพจหน่วยความจำที่ซ้ำกันเพื่อลดการใช้งาน RAM (Windows 10+) |

---

## รูปแบบการแจ้งเตือน (Notification Display)
เมื่อเปิดใช้งาน โปรแกรมจะแสดงข้อความแจ้งเตือนที่มุมขวาล่างของหน้าจอ:

```text
Clean Memory
ล้างหน่วยความจำแล้ว [ขนาดที่คืนได้]
จำนวนหน่วยความจำที่ใช้ได้ [ขนาด RAM ว่าง]
```

---

## วิธีการใช้งาน (Usage)
| โหมดการทำงาน | รูปแบบคำสั่ง / การใช้งาน | คำอธิบาย |
| :--- | :--- | :--- |
| **โหมดทั่วไป (GUI)** | ดับเบิลคลิก `CleanMemory.exe` | เคลียร์หน่วยความจำทันที พร้อมแสดงแถบแจ้งเตือนที่มุมขวาล่าง |
| **โหมดคอนโซล (CLI)** | `CleanMemory.exe` | แสดงรายละเอียดและสถิติการใช้งาน RAM ผ่านหน้าต่าง Console |
| **โหมดเงียบ (Silent)** | `CleanMemory.exe -silent` | เคลียร์หน่วยความจำทันทีโดยไม่แสดงแถบแจ้งเตือน (สำหรับ Task Scheduler) |

---

## การคอมไพล์จากซอร์สโค้ด (Build from Source)

### สิ่งที่จำเป็น
* Windows 7 / 8 / 8.1 / 10 / 11 (64-bit)
* Microsoft Visual Studio 2019 / 2022 / 2026 พร้อม C/C++ Desktop Development Build Tools

### คำสั่งคอมไพล์
```cmd
git clone https://github.com/phwyverysad/CleanMemory.git
cd CleanMemory

# รันสคริปต์คอมไพล์
build.bat
```

---

โปรเจกต์นี้เผยแพร่ภายใต้สัญญาอนุญาต [MIT License](LICENSE) - Copyright (c) 2026 phwyverysad
