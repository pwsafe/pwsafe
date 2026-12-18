/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/
// ImportXmlTest.cpp: Unit test for importing/exporting XML

#ifdef WIN32
#include "../ui/Windows/stdafx.h"
#endif

#include "os/file.h"
#include "os/dir.h"
#include "core/PWScore.h"
#include "core/PWSFilters.h"
#include "core/PWSdirs.h"
#include "core/XML/XMLFileHandlers.h"
#include "core/XML/XMLFileValidation.h"

#include "gtest/gtest.h"

#include <vector>

namespace {

std::string readFileUtf8(const stringT &filename)
{
  std::FILE *fp = pws_os::FOpen(filename, _T("rb"));
  EXPECT_NE(fp, nullptr);
  if (fp == nullptr) {
    return {};
  }

  const size_t length = pws_os::fileLength(fp);
  EXPECT_NE(length, static_cast<size_t>(-1));
  if (length == static_cast<size_t>(-1)) {
    pws_os::FClose(fp);
    return {};
  }
  std::vector<char> buffer(length);
  EXPECT_EQ(length, fread(buffer.data(), 1, length, fp));
  pws_os::FClose(fp);
  return std::string(buffer.begin(), buffer.end());
}

void writeFileUtf8(const stringT &filename, const std::string &content)
{
  std::FILE *fp = pws_os::FOpen(filename, _T("wb"));
  ASSERT_NE(fp, nullptr);
  ASSERT_EQ(content.size(), fwrite(content.data(), 1, content.size(), fp));
  ASSERT_EQ(0, pws_os::FClose(fp));
}

void removeSensitiveElement(const stringT &filename)
{
  std::string xml = readFileUtf8(filename);

  const std::string sensitiveTrue = "\t\t\t\t<sensitive>1</sensitive>\n";
  const std::string sensitiveFalse = "\t\t\t\t<sensitive>0</sensitive>\n";
  size_t pos = xml.find(sensitiveTrue);
  size_t len = sensitiveTrue.length();

  if (pos == std::string::npos) {
    pos = xml.find(sensitiveFalse);
    len = sensitiveFalse.length();
  }

  ASSERT_NE(pos, std::string::npos);
  xml.erase(pos, len);
  writeFileUtf8(filename, xml);
}

} // namespace

class ImportXmlTest : public testing::Test
{
protected:
  ImportXmlTest();

  void SetUp() override;
  void TearDown() override;

  void exportXml(PWScore &exportCore, const stringT &xmlFile, int expectedExports);
  void importXml(const stringT &xmlFile, int expectedImports);

  PWScore core;
  PWScore exportCore;
  stringT xsdFile = L"pwsafe.xsd";
  int numValidated, numImported, numSkipped, numPWHErrors, numRenamed, numNoPolicy;
  int numRenamedPolicies, numShortcutsRemoved, numEmptyGroupsImported;
};

ImportXmlTest::ImportXmlTest()
  : numValidated(0), numImported(0), numSkipped(0), numPWHErrors(0),
    numRenamed(0), numNoPolicy(0), numRenamedPolicies(0),
    numShortcutsRemoved(0), numEmptyGroupsImported(0)
{
}

void ImportXmlTest::SetUp()
{
  ASSERT_TRUE(pws_os::chdir(L"data"));
  // Depending on how this is run, the xsd file may be in one of two places:
  if (pws_os::FileExists(L"../../../xml/" + xsdFile)) { // we're running in the source tree
    xsdFile = L"../../../xml/" + xsdFile;
  } else if (pws_os::FileExists(L"../../../" + xsdFile)) { // we're running in the build tree
    xsdFile = L"../../../" + xsdFile;
  }
  ASSERT_TRUE(pws_os::FileExists(xsdFile));
}

void ImportXmlTest::TearDown()
{
  // Get exportCore to delete the commands it executed
  exportCore.ClearCommands();

  ASSERT_TRUE(pws_os::chdir(L".."));
}

void ImportXmlTest::exportXml(PWScore &exportCore, const stringT &xmlFile, int expectedExports)
{
  pws_os::DeleteAFile(xmlFile);

  CItemData::FieldBits bsFields;
  bsFields.set();
  int numExported(0);
  CReport rpt;

  ASSERT_EQ(exportCore.WriteXMLFile(StringX(xmlFile.c_str()), bsFields, _T(""), 0, 0,
                                    TCHAR('^'), _T(""), numExported, nullptr,
                                    false, &rpt),
            PWScore::SUCCESS);
  EXPECT_EQ(numExported, expectedExports);
  ASSERT_TRUE(pws_os::FileExists(xmlFile));
}

void ImportXmlTest::importXml(const stringT &xmlFile, int expectedImports)
{
  stringT xmlErrors, skippedList, pwhErrorList, renameList;
  CReport rpt;
  Command *cmd(nullptr);

  numValidated = numImported = numSkipped = numPWHErrors = numRenamed = numNoPolicy = 0;
  numRenamedPolicies = numShortcutsRemoved = numEmptyGroupsImported = 0;
  core.ReInit();

  const int status = core.ImportXMLFile(_T(""), xmlFile, xsdFile, false,
                                        xmlErrors, skippedList, pwhErrorList, renameList,
                                        numValidated, numImported, numSkipped,
                                        numPWHErrors, numRenamed, numNoPolicy,
                                        numRenamedPolicies, numShortcutsRemoved,
                                        numEmptyGroupsImported, rpt, cmd);

  ASSERT_EQ(status, PWScore::SUCCESS);
  EXPECT_EQ(numValidated, expectedImports);
  EXPECT_EQ(numImported, expectedImports);
  EXPECT_EQ(numSkipped, 0);
  EXPECT_EQ(numPWHErrors, 0);
  EXPECT_EQ(numRenamed, 0);
  EXPECT_EQ(numNoPolicy, 0);
  EXPECT_EQ(numRenamedPolicies, 0);
  EXPECT_EQ(numShortcutsRemoved, 0);
  EXPECT_EQ(numEmptyGroupsImported, 0);
  EXPECT_TRUE(xmlErrors.empty());
  EXPECT_TRUE(skippedList.empty());
  EXPECT_TRUE(pwhErrorList.empty());
  EXPECT_TRUE(renameList.empty());
  ASSERT_NE(cmd, nullptr);

  EXPECT_EQ(core.Execute(cmd), 0);
}

TEST_F(ImportXmlTest, export_import_custom_fields_roundtrip)
{
  const stringT exportFile = _T("import-xml-unit-test-customfields.xml");

  CItemData ci;
  ci.CreateUUID();
  ci.SetGroup(_T("network"));
  ci.SetTitle(_T("router"));
  ci.SetUser(_T("admin"));
  ci.SetPassword(_T("secret"));

  CustomFieldList fields;
  CustomField cf1;
  cf1.SetName(_T("Name"));
  cf1.SetValue(_T("Value"));
  cf1.SetSensitive(true);
  fields.push_back(cf1);

  CustomField cf2;
  cf2.SetName(_T("Wifi"));
  cf2.SetValue(_T("Test"));
  fields.push_back(cf2);

  ci.SetCustomFields(fields);

  const StringX rawFields = ci.GetCustomFieldsRaw();

  ASSERT_EQ(exportCore.Execute(AddEntryCommand::Create(&exportCore, ci)), 0);

  exportXml(exportCore, exportFile, 1);
  importXml(exportFile, 1);

  auto iter = core.Find(_T("network"), _T("router"), _T("admin"));
  ASSERT_NE(iter, core.GetEntryEndIter());
  auto item = core.GetEntry(iter);
  EXPECT_EQ(item.GetCustomFieldsRaw(), rawFields);

  const CustomFieldList importedFields = item.GetCustomFields();
  ASSERT_EQ(0U, importedFields.getErr());
  ASSERT_EQ(2U, importedFields.size());
  EXPECT_TRUE(importedFields[0].IsSensitive());
  EXPECT_FALSE(importedFields[1].IsSensitive());

  EXPECT_TRUE(pws_os::DeleteAFile(exportFile));
}

TEST_F(ImportXmlTest, export_import_custom_fields_special_chars_roundtrip)
{
  const stringT exportFile = _T("import-xml-unit-test-customfields-special.xml");

  CItemData ci;
  ci.CreateUUID();
  ci.SetGroup(_T("network"));
  ci.SetTitle(_T("router-special"));
  ci.SetUser(_T("admin"));
  ci.SetPassword(_T("secret"));

  CustomFieldList fields;
  CustomField cf;
  cf.SetName(_T("line\tname"));
  cf.SetValue(_T("slash\\ quote\" semi; row1\r\nrow2"));
  cf.SetSensitive(true);
  fields.push_back(cf);
  ci.SetCustomFields(fields);

  const StringX rawFields = ci.GetCustomFieldsRaw();

  ASSERT_EQ(exportCore.Execute(AddEntryCommand::Create(&exportCore, ci)), 0);

  exportXml(exportCore, exportFile, 1);
  importXml(exportFile, 1);

  auto iter = core.Find(_T("network"), _T("router-special"), _T("admin"));
  ASSERT_NE(iter, core.GetEntryEndIter());
  auto item = core.GetEntry(iter);
  EXPECT_EQ(item.GetCustomFieldsRaw(), rawFields);

  EXPECT_TRUE(pws_os::DeleteAFile(exportFile));
}

TEST_F(ImportXmlTest, export_import_custom_fields_utf8_roundtrip)
{
  const stringT exportFile = _T("import-xml-unit-test-customfields-utf8.xml");

  CItemData ci;
  ci.CreateUUID();
  ci.SetGroup(_T("network"));
  ci.SetTitle(_T("router-utf8"));
  ci.SetUser(_T("admin"));
  ci.SetPassword(_T("secret"));

  CustomFieldList fields;
  CustomField cf;
  cf.SetName(_T("cafe 名称"));
  cf.SetValue(_T("paard café Ελληνικά Пример 日本語"));
  fields.push_back(cf);
  ci.SetCustomFields(fields);

  const StringX rawFields = ci.GetCustomFieldsRaw();

  ASSERT_EQ(exportCore.Execute(AddEntryCommand::Create(&exportCore, ci)), 0);

  exportXml(exportCore, exportFile, 1);
  importXml(exportFile, 1);

  auto iter = core.Find(_T("network"), _T("router-utf8"), _T("admin"));
  ASSERT_NE(iter, core.GetEntryEndIter());
  auto item = core.GetEntry(iter);
  EXPECT_EQ(item.GetCustomFieldsRaw(), rawFields);

  EXPECT_TRUE(pws_os::DeleteAFile(exportFile));
}

TEST_F(ImportXmlTest, import_custom_fields_with_sensitive_element)
{
  const stringT exportFile = _T("import-xml-unit-test-customfields-sensitive.xml");

  CItemData ci;
  ci.CreateUUID();
  ci.SetGroup(_T("network"));
  ci.SetTitle(_T("router-sensitive"));
  ci.SetUser(_T("admin"));
  ci.SetPassword(_T("secret"));

  CustomFieldList fields;
  CustomField cf;
  cf.SetName(_T("ApiKey"));
  cf.SetValue(_T("abcdef"));
  cf.SetSensitive(true);
  fields.push_back(cf);
  ci.SetCustomFields(fields);

  ASSERT_EQ(exportCore.Execute(AddEntryCommand::Create(&exportCore, ci)), 0);

  exportXml(exportCore, exportFile, 1);
  importXml(exportFile, 1);

  auto iter = core.Find(_T("network"), _T("router-sensitive"), _T("admin"));
  ASSERT_NE(iter, core.GetEntryEndIter());
  const CustomFieldList importedFields = core.GetEntry(iter).GetCustomFields();
  ASSERT_EQ(0U, importedFields.getErr());
  ASSERT_EQ(1U, importedFields.size());
  EXPECT_TRUE(importedFields[0].IsSensitive());

  EXPECT_TRUE(pws_os::DeleteAFile(exportFile));
}

TEST_F(ImportXmlTest, import_custom_fields_without_sensitive_element_defaults_false)
{
  const stringT exportFile = _T("import-xml-unit-test-customfields-no-sensitive.xml");

  CItemData ci;
  ci.CreateUUID();
  ci.SetGroup(_T("network"));
  ci.SetTitle(_T("router-no-sensitive"));
  ci.SetUser(_T("admin"));
  ci.SetPassword(_T("secret"));

  CustomFieldList fields;
  CustomField cf;
  cf.SetName(_T("ApiKey"));
  cf.SetValue(_T("abcdef"));
  cf.SetSensitive(true);
  fields.push_back(cf);
  ci.SetCustomFields(fields);

  ASSERT_EQ(exportCore.Execute(AddEntryCommand::Create(&exportCore, ci)), 0);

  exportXml(exportCore, exportFile, 1);
  removeSensitiveElement(exportFile);
  importXml(exportFile, 1);

  auto iter = core.Find(_T("network"), _T("router-no-sensitive"), _T("admin"));
  ASSERT_NE(iter, core.GetEntryEndIter());
  const CustomFieldList importedFields = core.GetEntry(iter).GetCustomFields();
  ASSERT_EQ(0U, importedFields.getErr());
  ASSERT_EQ(1U, importedFields.size());
  EXPECT_FALSE(importedFields[0].IsSensitive());

  EXPECT_TRUE(pws_os::DeleteAFile(exportFile));
}

// The schema doesn't constrain a root element that it doesn't declare: given
// an xsi:type, Xerces accepts such a document whatever it contains. As the
// structure of what is read isn't checked then, it must be rejected up front.
TEST_F(ImportXmlTest, import_rejects_undeclared_root_element)
{
  const stringT importFile = _T("import-xml-unit-test-badroot.xml");
  const std::string entry = "<entry id=\"1\"><title>t</title><password>p</password><bogus/></entry>\n";
  const std::string xsi = "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
                          "xmlns:xs=\"http://www.w3.org/2001/XMLSchema\" xsi:type=\"xs:string\"";

  for (const std::string root : {"x", "passwordsafe xmlns=\"urn:x\""}) {
    SCOPED_TRACE(root);
    writeFileUtf8(importFile, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<" + root + " " + xsi + ">\n" +
                              entry + "</" + root.substr(0, root.find(' ')) + ">\n");

    stringT xmlErrors, skippedList, pwhErrorList, renameList;
    CReport rpt;
    Command *cmd(nullptr);
    core.ReInit();

    EXPECT_EQ(core.ImportXMLFile(_T(""), importFile, xsdFile, false,
                                 xmlErrors, skippedList, pwhErrorList, renameList,
                                 numValidated, numImported, numSkipped,
                                 numPWHErrors, numRenamed, numNoPolicy,
                                 numRenamedPolicies, numShortcutsRemoved,
                                 numEmptyGroupsImported, rpt, cmd),
              PWScore::XML_FAILED_VALIDATION);
    EXPECT_FALSE(xmlErrors.empty());
    delete cmd;
  }

  EXPECT_TRUE(pws_os::DeleteAFile(importFile));
}

// As above, for filters: these are also read from the header of a database
TEST_F(ImportXmlTest, filter_import_rejects_undeclared_root_element)
{
  const stringT filterXsdFile = PWSdirs::GetXMLDir() + PWSFilters::schema_filename;
#if defined(USE_XML_LIBRARY)
  if (!pws_os::FileExists(filterXsdFile))
    GTEST_SKIP() << "Filter schema not found";
#endif
  const std::string entry = "<filter_entry active=\"yes\"><title><rule>EQ</rule><logic>and</logic>"
                            "<test><string>q</string><case>0</case></test></title></filter_entry>";
  const std::string xsi = "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
                          "xmlns:xs=\"http://www.w3.org/2001/XMLSchema\" xsi:type=\"xs:string\"";
  stringT errors;

  // Control: a valid filter is imported
  PWSFilters filters;
  const std::string good = "<filters version=\"1\"><filter filtername=\"a\">" + entry + "</filter></filters>";
  EXPECT_EQ(filters.ImportFilterXMLFile(FPOOL_IMPORTED, StringX(good.begin(), good.end()), _T(""),
                                        filterXsdFile, errors, nullptr),
            PWScore::SUCCESS);
  EXPECT_EQ(filters.size(), 1U);

  // An entry within an entry, an entry and a value that aren't within a filter
  for (const std::string root : {"x", "filters xmlns=\"urn:x\""}) {
    SCOPED_TRACE(root);
    const std::string bad = "<" + root + " " + xsi + "><filter filtername=\"b\">"
                            "<filter_entry>" + entry + "</filter_entry></filter>" + entry +
                            "<string>s</string></" + root.substr(0, root.find(' ')) + ">";
    filters.clear();
    EXPECT_EQ(filters.ImportFilterXMLFile(FPOOL_IMPORTED, StringX(bad.begin(), bad.end()), _T(""),
                                          filterXsdFile, errors, nullptr),
              PWScore::XML_FAILED_VALIDATION);
    EXPECT_FALSE(errors.empty());
    EXPECT_TRUE(filters.empty());
  }
}

namespace {
  // Drives the parser-independent import handlers directly with element
  // sequences the schema would reject, as the handlers mustn't rely on the schema alone
  // to free what they allocate (run with ASan).
  // Can't use ImportFilterXMLFile directly because it doesn't allow skipping validation.
  class XMLFileHandlersTest : public testing::Test
  {
  protected:
    class Handlers : public XMLFileHandlers
    {
    public:
      Handlers()
      {
        // bValidation must be set to false so that ProcessStartElement doesn't return early and proceeds with
        // the allocations that are important for the following tests
        SetVariables(nullptr, false /* bValidation */, _T(""), _T('\0'), false,
                     nullptr, nullptr, nullptr, nullptr);
      }
      using XMLFileHandlers::ProcessStartElement;
      using XMLFileHandlers::ProcessEndElement;
    };
  };
}

TEST_F(XMLFileHandlersTest, AbortedImportFreesEntries)
{
  // Entries collected before parsing stopped, and the one being processed,
  // belong to the handlers until AddXMLEntries() is called
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  EXPECT_TRUE(h.ProcessStartElement(XLE_ENTRY));
  h.ProcessEndElement(XLE_ENTRY);
  EXPECT_TRUE(h.ProcessStartElement(XLE_ENTRY));
  EXPECT_FALSE(h.getIfErrors());
}

TEST_F(XMLFileHandlersTest, NestedHistoryEntry)
{
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  EXPECT_TRUE(h.ProcessStartElement(XLE_ENTRY));
  EXPECT_TRUE(h.ProcessStartElement(XLE_PWHISTORY));
  EXPECT_TRUE(h.ProcessStartElement(XLE_HISTORY_ENTRY));
  EXPECT_FALSE(h.ProcessStartElement(XLE_HISTORY_ENTRY));
  EXPECT_TRUE(h.getIfErrors());
}

TEST_F(XMLFileHandlersTest, HistoryEntriesOutsideEntry)
{
  // The end of a history entry outside an entry is rejected before the
  // history entry is freed, so the next one mustn't replace it
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  EXPECT_TRUE(h.ProcessStartElement(XLE_HISTORY_ENTRY));
  h.ProcessEndElement(XLE_HISTORY_ENTRY);
  EXPECT_TRUE(h.getIfErrors());
  EXPECT_FALSE(h.ProcessStartElement(XLE_HISTORY_ENTRY));
}

TEST_F(XMLFileHandlersTest, NestedCustomField)
{
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  EXPECT_TRUE(h.ProcessStartElement(XLE_ENTRY));
  EXPECT_TRUE(h.ProcessStartElement(XLE_CUSTOM_FIELD));
  EXPECT_FALSE(h.ProcessStartElement(XLE_CUSTOM_FIELD));
  EXPECT_TRUE(h.getIfErrors());
}

TEST_F(XMLFileHandlersTest, CustomFieldsOutsideEntry)
{
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  EXPECT_TRUE(h.ProcessStartElement(XLE_CUSTOM_FIELD));
  h.ProcessEndElement(XLE_CUSTOM_FIELD);
  EXPECT_TRUE(h.getIfErrors());
  EXPECT_FALSE(h.ProcessStartElement(XLE_CUSTOM_FIELD));
}

TEST_F(XMLFileHandlersTest, NestedEntry)
{
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  EXPECT_TRUE(h.ProcessStartElement(XLE_ENTRY));
  EXPECT_FALSE(h.ProcessStartElement(XLE_ENTRY));
  EXPECT_TRUE(h.getIfErrors());

  // Both end tags are still seen, but there's only one entry to collect
  h.ProcessEndElement(XLE_ENTRY);
  h.ProcessEndElement(XLE_ENTRY);
  EXPECT_EQ(1U, h.getVDB_Entries().size());
  EXPECT_EQ(1, h.getNumEntries());
}

TEST_F(XMLFileHandlersTest, ConsecutiveEntries)
{
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  for (int i = 0; i < 2; i++) {
    EXPECT_TRUE(h.ProcessStartElement(XLE_ENTRY));
    h.ProcessEndElement(XLE_ENTRY);
  }
  EXPECT_FALSE(h.getIfErrors());
  ASSERT_EQ(2U, h.getVDB_Entries().size());
  EXPECT_NE(h.getVDB_Entries()[0], h.getVDB_Entries()[1]);
}

TEST_F(XMLFileHandlersTest, EntryElementsOutsideEntry)
{
  for (int element = XLE_GROUP; element < XLE_LAST_ELEMENT; element++) {
    SCOPED_TRACE(element);

    Handlers before;
    EXPECT_TRUE(before.ProcessStartElement(XLE_PASSWORDSAFE));
    before.ProcessEndElement(element);
    EXPECT_TRUE(before.getIfErrors());

    // A completed entry mustn't be modified
    Handlers after;
    EXPECT_TRUE(after.ProcessStartElement(XLE_PASSWORDSAFE));
    EXPECT_TRUE(after.ProcessStartElement(XLE_ENTRY));
    after.ProcessEndElement(XLE_ENTRY);
    EXPECT_FALSE(after.getIfErrors());
    after.ProcessEndElement(element);
    EXPECT_TRUE(after.getIfErrors());
  }
}

TEST_F(XMLFileHandlersTest, SymbolsInNamedPolicy)
{
  Handlers h;
  EXPECT_TRUE(h.ProcessStartElement(XLE_PASSWORDSAFE));
  EXPECT_TRUE(h.ProcessStartElement(XLE_POLICY));
  h.ProcessEndElement(XLE_SYMBOLS);
  EXPECT_FALSE(h.getIfErrors());
}

TEST_F(XMLFileHandlersTest, CustomFieldElementsOutsideCustomField)
{
  for (int element = XLE_CUSTOM_FIELD; element <= XLE_CUSTOM_FIELD_SENSITIVE; element++) {
    SCOPED_TRACE(element);

    Handlers inside;
    EXPECT_TRUE(inside.ProcessStartElement(XLE_PASSWORDSAFE));
    EXPECT_TRUE(inside.ProcessStartElement(XLE_ENTRY));
    EXPECT_TRUE(inside.ProcessStartElement(XLE_CUSTOM_FIELD));
    // No start element is needed for the field's children: the handlers only check
    // that the custom field is open, and leave matching tags to the XML parser
    inside.ProcessEndElement(element);
    EXPECT_FALSE(inside.getIfErrors());

    Handlers outside;
    EXPECT_TRUE(outside.ProcessStartElement(XLE_PASSWORDSAFE));
    EXPECT_TRUE(outside.ProcessStartElement(XLE_ENTRY));
    outside.ProcessEndElement(element);
    EXPECT_TRUE(outside.getIfErrors());
  }
}

TEST_F(XMLFileHandlersTest, HistoryElementsOutsideHistoryEntry)
{
  for (int element = XLE_HISTORY_ENTRY; element <= XLE_OLDPASSWORD; element++) {
    SCOPED_TRACE(element);

    Handlers inside;
    EXPECT_TRUE(inside.ProcessStartElement(XLE_PASSWORDSAFE));
    EXPECT_TRUE(inside.ProcessStartElement(XLE_ENTRY));
    EXPECT_TRUE(inside.ProcessStartElement(XLE_HISTORY_ENTRY));
    // No start element needed, as in CustomFieldElementsOutsideCustomField
    inside.ProcessEndElement(element);
    EXPECT_FALSE(inside.getIfErrors());

    Handlers outside;
    EXPECT_TRUE(outside.ProcessStartElement(XLE_PASSWORDSAFE));
    EXPECT_TRUE(outside.ProcessStartElement(XLE_ENTRY));
    outside.ProcessEndElement(element);
    EXPECT_TRUE(outside.getIfErrors());
  }
}
