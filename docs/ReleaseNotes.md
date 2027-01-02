This note describes the new features, fixed bugs and known problems with the latest versions of Password Safe. For a short description of
Password Safe, please see the accompanying [**README.md**](../README.md) file. For more information on the product and the project, please visit
https://pwsafe.org/. Details about changes to older releases may be found in the file ChangeLog.txt.

In the following, SFxxxx refers to Bug Reports, Feature Requests and Support Requests in PasswordSafe SourceForge Project tickets, and GHxxxx refers to issues in the PasswordSafe GitHub project.

PasswordSafe 3.75.0pre Release ??? ?? 2027
==========================================
Bugs fixed in 3.75.0pre
-----------------------

New Features in 3.75.0pre
-------------------------
* [GH1873](https://github.com/pwsafe/pwsafe/issues/1873) Added "Auth code" to the draggable items in the dragbar.
* The minimum number of key stretching iterations has been raised from 327,680 to 524,288, to keep up with faster hardware. Databases with a lower value are updated the next time they're saved, after which opening and saving them takes somewhat longer.
* The "Unlock Difficulty" slider in the Security options is now logarithmic: each step increases the time to open and save a database by the same proportion. The slider's position may differ from previous versions for the same database, but the database's setting is unchanged unless the slider is moved.

PasswordSafe 3.74.0 Release Dec 24 2026
=======================================
Bugs fixed in 3.74.0
--------------------
* [GH1997](https://github.com/pwsafe/pwsafe/issues/1997) It's now possible to remove a malformed filter that's stored in the database by clicking on "No" in the error message.
* [GH1963](https://github.com/pwsafe/pwsafe/issues/1963) The MSI installer now removes previous version when updating to the latest. Stored passwords and preference settings are preserved.
* [GH1953](https://github.com/pwsafe/pwsafe/issues/1953) When dragging an entry with a named password policy between instances (drag & drop), the named policy is now added correctly to the receiver.
* [GH1889](https://github.com/pwsafe/pwsafe/issues/1889) The 'Apply' button is no longer enabled when no change was made in an entry's data (regression).
* [SF1639](https://sourceforge.net/p/passwordsafe/bugs/1639/) Changed View->Subviews menu item "Entries with Expiry dates" to "Entries with an Expiry Date",
 as an entry can only have one expiry date.
* [SF1638](https://sourceforge.net/p/passwordsafe/bugs/1638/) Find now also searches attachment file name and title fields.
* [SF1637](https://sourceforge.net/p/passwordsafe/bugs/1637/) Notes no longer scroll to the bottom when an entry is opened with "Show Notes in Edit" enabled.
* Password history is now maintained correctly across platforms, e.g., between Windows and Linux implementations.

New Features in 3.74.0
----------------------
* The status bar's "copied" indication now blinks briefly when a value is copied to the clipboard, making it easier to notice.


PasswordSafe 3.73.0 Release October 8 2026
=========================================
Bugs fixed in 3.73.0
--------------------
* A security vulnerability related to V4 attachments has been fixed. A maliciously crafted PasswordSafe V4 database could cause out of bounds writes to memory, leading to application crash. No exploits of this have been reported in the wild. This affects Windows, Linux and iOS versions of the program. The android version doesn't support V4 attachments, and is therefore unaffected. Thanks to Fahad Awwad Alotaibi for reporting and helping resolve this issue in a prompt and professional manner.
* [GH1946](https://github.com/pwsafe/pwsafe/issues/1946) Version numbers are now consistent with standard in that no leading zeroes are displayed (e.g., 3.72.2 instead of 3.72.02).

New Features in 3.73.0
----------------------
* [GH1938](https://github.com/pwsafe/pwsafe/issues/1938) Alias entries may now have their own 2-factor (TOTP) authentication key. If present, this will be used instead of the base entry's.

PasswordSafe 3.72.2 Release September 6 2026
============================================
Bugs Fixed in 3.72.2
--------------------
* [GH1898](https://github.com/pwsafe/pwsafe/issues/1898) Arrow keys can now be used to navigate between Custom Value rows.
* [GH1892](https://github.com/pwsafe/pwsafe/issues/1892) Regression: In the Add/Edit dialog's Basic tab, Alt-N (or the equivalent for non-English languages) set the keyboard focus to the Notes field.
* [SF1636](https://sourceforge.net/p/passwordsafe/bugs/1636/) Minor UI issues in Custom Values display (column width) and edit (use correct font).
* [SF1635](https://sourceforge.net/p/passwordsafe/bugs/1635/) Values in password subset dialog are no longer truncated.
* [SF1614](https://sourceforge.net/p/passwordsafe/bugs/1614/) The Find search bar's visibility state is now consistently persistent.
* [GH1889](https://github.com/pwsafe/pwsafe/issues/1889) Regression: 'Apply' button now enabled only when a change is made to the entry.
* [GH1092](https://github.com/pwsafe/pwsafe/issues/1092) Regression: Last size and position maintained correctly across scaling other than 100%.

New Features in 3.72.2
-------------------------
* Users can now turn off the tooltips displayed in the Virtual Keyboard by clearing the new "Display Tooltips" checkbox. This is useful when the tooltips hide some of the buttons.

PasswordSafe 3.72.1 Release July 3 2026
=======================================
Bugs Fixed in 3.72.1
----------------------- 

* Password text wasn't centered correctly on displays with scaling other than 100%.
* [GH1845](https://github.com/pwsafe/pwsafe/issues/1845), [SF1629](https://sourceforge.net/p/passwordsafe/bugs/1629/) All check boxes and radio buttons displayed correctly on scaled displays (regression).
* [GH1842](https://github.com/pwsafe/pwsafe/issues/1842), [SF1632](https://sourceforge.net/p/passwordsafe/bugs/1632/) Notes Word Wrap is handled correctly again (regression).
* [GH1841](https://github.com/pwsafe/pwsafe/issues/1841) Notes text is no longer selected when switching from Custom Fields to Notes tab.
* [GH1836](https://github.com/pwsafe/pwsafe/issues/1836) Restore main window correctly on displays with scaling other than 100%.

PasswordSafe 3.72.0 Release June 20 2026
========================================
Bugs Fixed in 3.72.0
-----------------------
* Improved font scale handling - should resolve font size issues on high resolution displays.
* [GH1749](https://github.com/pwsafe/pwsafe/issues/1749) In the Master Password Setup window, "Show Master Password" is no longer truncated on some displays.
* [GH1092](https://github.com/pwsafe/pwsafe/issues/1092), [SF1595](https://sourceforge.net/p/passwordsafe/bugs/1595/) Size and position of main window is now correctly restored on scaled displays.
* [SF1630](https://sourceforge.net/p/passwordsafe/bugs/1630/) Keep password expiry date when both password and password expiry are changed; don't clear a non-recurring expiry when the password's changed.
* [SF1628](https://sourceforge.net/p/passwordsafe/bugs/1628/) Custom values can now be copied to the clipboard in read-only mode via Ctrl-C and right-click->Copy Value.

New Features in 3.72.0
-------------------------
* [GH1196](https://github.com/pwsafe/pwsafe/issues/1196) Dark display mode support: Password Safe now supports the system display mode, as well as setting the mode directly via Manage->Options->Display->Display Mode. This change also updates the general "look & feel" of the app to the current Windows theme. Known limitations:
  * The Date picker and keyboard shortcut controls do not switch to dark theme
  * The Customize Toolbar dialog does not switch to dark theme
* Custom Field support has been added to the more advanced features:
  * Filters
  * XML and Text import and export
  * Comparison, Sync and Merge databases
  * [SF938](https://sourceforge.net/p/passwordsafe/feature-requests/938/) Custom field values may now be selected by name and copied via a "Copy Custom Field Value..." submenu in the entry context popup menu.
  * [SF936](https://sourceforge.net/p/passwordsafe/feature-requests/936/) Notes and Custom fields layout now overlap, selectable by tabs, resulting in a more compact and less cluttered layout.
  * [SF935](https://sourceforge.net/p/passwordsafe/feature-requests/935/) Autotype: Specifying '\v{name}' in the autotype text will cause the corresponding value to be autotyped.

PasswordSafe 3.71.0 Release March 27 2026
=========================================

Bugs Fixed in 3.71.0
--------------------
* [SF1623](https://sourceforge.net/p/passwordsafe/bugs/1623/) File paths may be enclosed in double-quotes in "Master Password Entry" and File->Compare dialogs.
* [SF933](https://sourceforge.net/p/passwordsafe/feature-requests/933/) 'Back' button has been added to final 'Export' windows, allowing re-exporting with changed parameters.

New Features in 3.71.0
----------------------
* Custom fields can now be added to each entry. That is, fields with user-defined names and values. Note that the following functions currently do not support custom fields:
  * Filters
  * XML and Text import and export
  * Comparison, Sync and Merge databases

Support custom fields will be added to the above in a future release.
