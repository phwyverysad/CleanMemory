<div align="center">

# CleanMemory

**โปรแกรมล้างหน่วยความจำ (RAM) ขนาดพกพาสำหรับ Windows สั่งการล้างระดับ Kernel ครบ 8 ส่วนในคลิกเดียว พร้อมแจ้งเตือนมุมขวาล่าง**

[![Platform](https://img.shields.io/badge/Platform-Windows%207%20%7C%208%20%7C%208.1%20%7C%2010%20%7C%2011-0078D6?style=flat-square&logo=windows&logoColor=white)](https://github.com/phwyverysad/CleanMemory)
[![Language](https://img.shields.io/badge/Language-C%20%28Win32%20%2F%20NTDLL%29-00599C?style=flat-square&logo=c&logoColor=white)](https://en.wikipedia.org/wiki/C_(programming_language))
[![License](https://img.shields.io/badge/License-MIT-green.svg?style=flat-square)](LICENSE)
[![Download](https://img.shields.io/badge/Download-CleanMemory.exe-brightgreen?style=flat-square)](https://github.com/phwyverysad/CleanMemory/raw/main/CleanMemory.exe)

</div>

---

## ฟีเจอร์หลัก (Features)
* **ล้าง RAM ทันที**: ดับเบิลคลิกเพื่อเคลียร์หน่วยความจำทันทีโดยไม่ต้องรอกดปุ่มใดๆ
* **สิทธิ์ Administrator ในตัว**: ฝัง UAC Manifest เพื่อขอสิทธิ์ Admin ในการจัดการ Native Kernel Memory
* **แจ้งเตือนมุมขวาล่าง**: แสดงแถบแจ้งเตือนกระชับ แจ้งขนาด RAM ที่คืนได้และ RAM คงเหลือ
* **รองรับโหมดเงียบ (Silent)**: ใส่คำสั่ง `-silent` เพื่อรันเบื้องหลังร่วมกับ Task Scheduler ได้
* **ไฟล์เดียวจบ (Standalone)**: ขนาดเล็ก พกพาไปใช้ได้ทุกเครื่อง ไม่ต้องติดตั้ง ไม่ต้องพึ่งพา Runtime

---

## ส่วนของหน่วยความจำที่จัดการ (8 Memory Lists)
1. **Working Set** — ล้างชุดการทำงานของทุกโปรเซสในระบบ
2. **System File Cache** — ล้างและตัดทอนแคชไฟล์ของ Windows
3. **Modified Page List** — ฟลัชเพจหน่วยความจำที่แก้ไขลงดิสก์
4. **Standby List** — ล้างแคชสแตนด์บายทั้งหมด
5. **Standby List (Priority 0)** — ล้างแคชสแตนด์บายระดับความสำคัญต่ำสุด
6. **Modified File Cache** — ฟลัชแคชไฟล์วอลุ่มดิสก์ทั้งหมด
7. **Registry Cache** — จัดระเบียบและล้างแคช Registry (Windows 8.1+)
8. **Combine Memory Lists** — รวมเพจหน่วยความจำที่ซ้ำกัน (Windows 10+)

---

## วิธีการใช้งาน (Usage)
* **ดับเบิลคลิก `CleanMemory.exe`**: เคลียร์ RAM ทันที พร้อมแสดงแถบแจ้งเตือนที่มุมขวาล่าง
* **รันแบบเงียบผ่านคำสั่ง**:
  ```cmd
  CleanMemory.exe -silent
  ```

> **หมายเหตุสำหรับ Windows SmartScreen**:
> หากเปิดใช้งานครั้งแรกแล้วพบหน้าต่างแจ้งเตือนสีฟ้าของ Windows SmartScreen (เนื่องจากเป็นโปรแกรม Open Source ที่ดาวน์โหลดใหม่จาก GitHub) ให้กดที่ **"ข้อมูลเพิ่มเติม (More info)"** แล้วเลือก **"ยืนยันการเรียกใช้ (Run anyway)"** เพื่อเริ่มใช้งานตามปกติ

---

## การคอมไพล์ (Build from Source)
เปิด Developer Command Prompt ของ Visual Studio แล้วรัน:
```cmd
git clone https://github.com/phwyverysad/CleanMemory.git
cd CleanMemory
build.bat
```

---

โปรเจกต์นี้เผยแพร่ภายใต้สัญญาอนุญาต [MIT License](LICENSE) - Copyright (c) 2026 phwyverysad
