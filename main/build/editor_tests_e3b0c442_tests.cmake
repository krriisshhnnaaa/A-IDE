add_test([=[BufferTest.LoadSaveRoundTrip]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=BufferTest.LoadSaveRoundTrip]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[BufferTest.LoadSaveRoundTrip]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/BufferTest.cpp:12]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[BufferTest.SearchForwardAndBackwardWithWrap]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=BufferTest.SearchForwardAndBackwardWithWrap]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[BufferTest.SearchForwardAndBackwardWithWrap]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/BufferTest.cpp:43]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[UndoStackTest.GroupedUndoAndRedo]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=UndoStackTest.GroupedUndoAndRedo]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[UndoStackTest.GroupedUndoAndRedo]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/BufferTest.cpp:69]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[SyntaxTest.LanguageDetection]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=SyntaxTest.LanguageDetection]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[SyntaxTest.LanguageDetection]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/SyntaxTest.cpp:8]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[SyntaxTest.HighlightsKeywordsTypesStringsNumbersAndComments]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=SyntaxTest.HighlightsKeywordsTypesStringsNumbersAndComments]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[SyntaxTest.HighlightsKeywordsTypesStringsNumbersAndComments]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/SyntaxTest.cpp:16]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[SyntaxTest.OverlaysSearchMatches]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=SyntaxTest.OverlaysSearchMatches]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[SyntaxTest.OverlaysSearchMatches]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/SyntaxTest.cpp:46]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[InputDecoderTest.ParsesEscapeAndArrowSequences]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=InputDecoderTest.ParsesEscapeAndArrowSequences]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[InputDecoderTest.ParsesEscapeAndArrowSequences]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/EditorTest.cpp:42]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[EditorTest.InsertAutoIndentAndUndoRedo]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=EditorTest.InsertAutoIndentAndUndoRedo]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[EditorTest.InsertAutoIndentAndUndoRedo]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/EditorTest.cpp:56]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[EditorTest.MotionsYankDeletePasteAndSearch]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=EditorTest.MotionsYankDeletePasteAndSearch]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[EditorTest.MotionsYankDeletePasteAndSearch]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/EditorTest.cpp:81]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[EditorTest.DirtyQuitProtectionAndSaveQuit]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=EditorTest.DirtyQuitProtectionAndSaveQuit]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[EditorTest.DirtyQuitProtectionAndSaveQuit]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/EditorTest.cpp:103]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[EditorTest.GenCommandInvokesHandlerAndReportsErrors]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=EditorTest.GenCommandInvokesHandlerAndReportsErrors]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[EditorTest.GenCommandInvokesHandlerAndReportsErrors]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/EditorTest.cpp:132]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[ConfigManagerTest.LoadsAndSavesEnvFile]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=ConfigManagerTest.LoadsAndSavesEnvFile]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[ConfigManagerTest.LoadsAndSavesEnvFile]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/ContextGenTest.cpp:59]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[ConfigManagerTest.FallsBackToAgyInfoWhenEnvMissing]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=ConfigManagerTest.FallsBackToAgyInfoWhenEnvMissing]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[ConfigManagerTest.FallsBackToAgyInfoWhenEnvMissing]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/ContextGenTest.cpp:77]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[OutputParserTest.ParsesFencedAndDirectJsonResponses]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=OutputParserTest.ParsesFencedAndDirectJsonResponses]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[OutputParserTest.ParsesFencedAndDirectJsonResponses]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/ContextGenTest.cpp:87]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[OutputParserTest.ReportsApiErrorsAndMalformedJson]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=OutputParserTest.ReportsApiErrorsAndMalformedJson]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[OutputParserTest.ReportsApiErrorsAndMalformedJson]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/ContextGenTest.cpp:114]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[ContextGeneratorTest.ExecutesJqSendsBundleSavesEnggAndDeletesTempJson]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=ContextGeneratorTest.ExecutesJqSendsBundleSavesEnggAndDeletesTempJson]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[ContextGeneratorTest.ExecutesJqSendsBundleSavesEnggAndDeletesTempJson]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/ContextGenTest.cpp:124]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[ContextGeneratorTest.CleansUpTempJsonOnApiFailure]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=ContextGeneratorTest.CleansUpTempJsonOnApiFailure]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[ContextGeneratorTest.CleansUpTempJsonOnApiFailure]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/ContextGenTest.cpp:189]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[ContextGeneratorTest.SeparatesArtifactsByTargetFilename]=]  /home/krishnang/startup/code/main/build/editor_tests [==[--gtest_filter=ContextGeneratorTest.SeparatesArtifactsByTargetFilename]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[ContextGeneratorTest.SeparatesArtifactsByTargetFilename]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[/home/krishnang/startup/code/main/tests/ContextGenTest.cpp:210]==]
    WORKING_DIRECTORY [==[/home/krishnang/startup/code/main/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
set(editor_tests_TESTS [==[BufferTest.LoadSaveRoundTrip]==] [==[BufferTest.SearchForwardAndBackwardWithWrap]==] [==[UndoStackTest.GroupedUndoAndRedo]==] [==[SyntaxTest.LanguageDetection]==] [==[SyntaxTest.HighlightsKeywordsTypesStringsNumbersAndComments]==] [==[SyntaxTest.OverlaysSearchMatches]==] [==[InputDecoderTest.ParsesEscapeAndArrowSequences]==] [==[EditorTest.InsertAutoIndentAndUndoRedo]==] [==[EditorTest.MotionsYankDeletePasteAndSearch]==] [==[EditorTest.DirtyQuitProtectionAndSaveQuit]==] [==[EditorTest.GenCommandInvokesHandlerAndReportsErrors]==] [==[ConfigManagerTest.LoadsAndSavesEnvFile]==] [==[ConfigManagerTest.FallsBackToAgyInfoWhenEnvMissing]==] [==[OutputParserTest.ParsesFencedAndDirectJsonResponses]==] [==[OutputParserTest.ReportsApiErrorsAndMalformedJson]==] [==[ContextGeneratorTest.ExecutesJqSendsBundleSavesEnggAndDeletesTempJson]==] [==[ContextGeneratorTest.CleansUpTempJsonOnApiFailure]==] [==[ContextGeneratorTest.SeparatesArtifactsByTargetFilename]==])
