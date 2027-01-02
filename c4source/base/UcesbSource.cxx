/******************************************************************************
 *   Copyright (C) 2024 GSI Helmholtzzentrum für Schwerionenforschung GmbH    *
 *   Copyright (C) 2024 Members of HISPEC/DESPEC Collaboration                *
 *                                                                            *
 *             This software is distributed under the terms of the            *
 *                 GNU General Public Licence (GPL) version 3,                *
 *                    copied verbatim in the file "LICENSE".                  *
 *                                                                            *
 * In applying this license GSI does not waive the privileges and immunities  *
 * granted to it by virtue of its status as an Intergovernmental Organization *
 * or submit itself to any jurisdiction.                                      *
 ******************************************************************************
 *                            R3BRoot Developers                              *
 *                                06.05.25                                    *
 ******************************************************************************/

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

// FairRoot
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunOnline.h"

// ROOT
#include "THttpServer.h"

// c4
#include "EventHeader.h"
#include "UcesbSource.h"
#include "c4Logger.h"

#include "ext_data_client.h"

namespace
{
    volatile sig_atomic_t gStopWaiting = 0;

    void StopWaiting(int)
    {
        gStopWaiting = 1;
    }
}

UcesbSource::UcesbSource(const TString& FileName,
                               const TString& NtupleOptions,
                               const TString& UcesbPath,
                               EXT_STR_h101* event,
                               size_t event_size)
    : FairSource()
    , fFd(nullptr)
    , fClient()
    , fStructInfo()
    , fFileName(FileName)
    , fNtupleOptions(NtupleOptions)
    , fUcesbPath(UcesbPath)
    , fNEvent(0)
    , fEvent(event)
    , fEventSize(event_size)
    , fLastEventNo(-1)
    , fEventHeader(nullptr)
    , fInputFile()
    , fEntryMax(0)
    , fReaders(new TObjArray())
    , fTimeStitcherPath()
    , fTimeStitcherOptions()
{
}

UcesbSource::~UcesbSource()
{
    c4LOG(debug2, "UcesbSource destructor.");
    if (fReaders)
    {
        fReaders->Delete();
        delete fReaders;
    }
    Close();
}

Bool_t UcesbSource::Init()
{
    // Register of EventHeader in the output root file

    c4LOG(debug2, "checking whether EventHeader has been defined in FairRun");
    auto run = FairRun::Instance();
    auto EvtHead = dynamic_cast<EventHeader*>(run->GetEventHeader());
    if (EvtHead)
    {
        c4LOG(info, "EventHeader. was defined properly - success!");
    }
    else
    {
        EvtHead = new EventHeader();
        run->SetEventHeader(EvtHead); // Implicit conversion and transfer ownership to FairRun
        c4LOG(warn, "EventHeader. has been created from EventHeader");
    }

    Bool_t status;
    std::ostringstream command;

    int statusPipe[2] = { -1, -1 };

    if (fTimeStitcherPath.Length()) {
        /* pclose() only gives the exit status of the last program, the
         * unpacker.  So each program also reports to this pipe when it stops.
         */
        if (pipe(statusPipe) != 0)
        {
            c4LOG(fatal, "pipe() failed");
            return kFALSE;
        }
        fcntl(statusPipe[0], F_SETFD, FD_CLOEXEC);
        fcntl(statusPipe[0], F_SETFL, O_NONBLOCK);

	command << "{ " << fTimeStitcherPath << " " << fFileName << " " 
	    << fTimeStitcherOptions << " --output=-; "
	    << "echo stitcher $? >/dev/fd/" << statusPipe[1] << "; }"
	    << " | { " << fUcesbPath << " file://- "
	    << "--ntuple=" << fNtupleOptions << ",STRUCT,-";
    }
    else {
        /* Call ucesb with this command */
        command << fUcesbPath << " " << fFileName << " "
	    << "--ntuple=" << fNtupleOptions << ",STRUCT,-"; // just STRUCT
    }

    if (fLastEventNo != -1)
    {
        command << " --max-events=" << fLastEventNo;
    }
    if (statusPipe[1] != -1)
    {
        command << "; status=$?; echo unpacker $status >/dev/fd/" << statusPipe[1]
                << "; exit $status; }";
    }
    c4LOG(debug2, "Calling ucesb with command: " + command.str());

    /* Fork off ucesb (calls fork() and pipe()) */
    fFd = fLiveStream ? StartUnpacker(command.str()) : popen(command.str().c_str(), "r");
    if (statusPipe[1] != -1)
    {
        close(statusPipe[1]);
        fStatusFd = statusPipe[0];
    }
    if (nullptr == fFd)
    {
        c4LOG(fatal, "popen() failed");
        return kFALSE;
    }

    /* Connect to forked instance */
    status = fClient.connect(fileno(fFd));
    if (kFALSE == status)
    {
        c4LOG(error, "ext_data_clnt::connect() failed");
        c4LOG(fatal, "ucesb error: " << fClient.last_error());
        return kFALSE;
    }

    // Open configuration file with runid values if needed in this step
    fInputFile.open(fInputFileName.Data(), std::fstream::in);
    if (!fInputFile.is_open())
    {   
        c4LOG(warn, "Input file for RunIds could not be open, it is Ok!");
    }
    else
    {
        c4LOG(info, "Input file for RunIds " << fInputFileName.Data() << " is open!");
        fInputFile.clear();
        fInputFile.seekg(0, std::ios::beg);
    }

    return kTRUE;
}

/* Like popen(), but in a process group of its own, so that StopUnpacker() also
 * reaches the time stitcher.
 */
FILE* UcesbSource::StartUnpacker(const std::string& command)
{
    int data[2];
    if (pipe2(data, O_CLOEXEC) != 0)
        return nullptr;
    fUnpacker = fork();
    if (fUnpacker == 0)
    {
        setpgid(0, 0);
        dup2(data[1], STDOUT_FILENO);
        execl("/bin/sh", "sh", "-c", command.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    close(data[1]);
    if (fUnpacker < 0)
    {
        close(data[0]);
        return nullptr;
    }
    setpgid(fUnpacker, fUnpacker); /* Also here, as either process may run first. */
    return fdopen(data[0], "r");
}

/* Returns kFALSE if the programs had to be told to stop, e.g. because they
 * were waiting for a stream that sends nothing. Then their status means nothing.
 */
Bool_t UcesbSource::StopUnpacker(int& status)
{
    auto stopsWithin = [&](int milliseconds)
    {
        for (int waited = 0; ; waited += 20)
        {
            pid_t ret = waitpid(fUnpacker, &status, WNOHANG);
            if (ret == fUnpacker)
                return true;
            if (ret == -1 && errno != EINTR)
                c4LOG(fatal, "waitpid() failed: " << strerror(errno));
            if (waited >= milliseconds)
                return false;
            usleep(20000);
        }
    };

    Bool_t stopped = stopsWithin(fEndOfInput ? 5000 : 0);
    if (!stopped)
    {
        for (int sig : { SIGINT, SIGTERM, SIGKILL })
        {
            kill(-fUnpacker, sig);
            if (stopsWithin(1000))
                break;
        }
        kill(-fUnpacker, SIGTERM); /* In case only the shell has stopped. */
    }
    fUnpacker = -1;
    return stopped;
}

/* Wait for the next event, and meanwhile serve the web page and look for Ctrl-C.
 * FairRunOnline only does that after an event.
 */
int UcesbSource::WaitForEvent()
{
    using clock = std::chrono::steady_clock;
    const auto interval = std::chrono::milliseconds(50);

    int ret = fClient.fetch_event(fEvent, fEventSize);
    if (ret != -1 || errno != EAGAIN)
        return ret;

    auto run = FairRunOnline::Instance();
    THttpServer* server = run ? run->GetHttpServer() : nullptr;

    struct sigaction action = {};
    struct sigaction previous;
    action.sa_handler = StopWaiting;
    sigemptyset(&action.sa_mask);
    gStopWaiting = 0;
    sigaction(SIGINT, &action, &previous);

    pollfd input = { fileno(fFd), POLLIN, 0 };
    int error = EAGAIN;
    while (ret == -1 && error == EAGAIN && !gStopWaiting)
    {
        poll(&input, 1, interval.count());
        if (server && clock::now() - fLastServed >= interval)
        {
            server->ProcessRequests();
            fLastServed = clock::now();
        }
        ret = fClient.fetch_event(fEvent, fEventSize);
        error = errno;
    }

    sigaction(SIGINT, &previous, nullptr);
    return gStopWaiting ? kStopped : ret;
}

Bool_t UcesbSource::InitUnpackers()
{
    // Register of EventHeader in the output root file
    FairRootManager* frm = FairRootManager::Instance();
    c4LOG_IF(fatal, !frm, "FairRootManager no found");

    fEventHeader = dynamic_cast<EventHeader*>(frm->GetObject("EventHeader."));
    if (!fEventHeader)
    {
        c4LOG(error, "EventHeader. was not defined properly!");
    }
    // CEJ: changed this because we don't need multiple success statements for the header from UCESB

    /* Initialize all readers */
    for (int i = 0; i < fReaders->GetEntriesFast(); ++i)
    {
        if (!((c4Reader*)fReaders->At(i))->Init(&fStructInfo))
        {
            c4LOG(fatal, "UCESB error: " << fClient.last_error());
            return kFALSE;
        }
    }

    /* Setup client */
    /* this is the version for ucesb setup with extended mapping info */
    uint32_t struct_map_success = 0;
    Bool_t status = fClient.setup(NULL, 0, &fStructInfo, &struct_map_success, fEventSize);
    if (status != 0)
    {
        // perror("ext_data_clnt::setup()");
        c4LOG(error, "ext_data_clnt::setup() failed");
        c4LOG(fatal, "UCESB error: " << fClient.last_error());
        return kFALSE;
    }
    /*
     * It is not needed, that *all* items are matched.
     * However, mapping should fail, if items are requested that don't exist
     * on the server, or if items are requested with wrong parameters.
     * See ucesb/hbook/ext_data_client.h for more information.
     */
    uint32_t map_ok = EXT_DATA_ITEM_MAP_OK | EXT_DATA_ITEM_MAP_NO_DEST;
    if (struct_map_success & ~(map_ok))
    {
        c4LOG(warn, "ext_data_clnt::setup() failed to map all items:");
        ext_data_struct_info_print_map_success(fStructInfo, stderr, map_ok);
        /* FairRunOnline::Init() ignores the return value from
         * GetSource()->InitUnpackers(); so do a (FATAL) error.
         */
        c4LOG(error,
               "ext_data_clnt::setup() mapping failure may "
               "cause unexpected analysis results due to missing "
               "data members. Unpacker needs fixing.");
        return kFALSE;
    }

    if (fLiveStream && fClient.nonblocking_fd() == -1)
    {
        c4LOG(fatal, "ext_data_clnt::nonblocking_fd() failed: " << fClient.last_error());
        return kFALSE;
    }

    return kTRUE;
}

void UcesbSource::SetParUnpackers()
{
    for (int i = 0; i < fReaders->GetEntriesFast(); ++i)
    {
        ((c4Reader*)fReaders->At(i))->SetParContainers();
    }
}

Bool_t UcesbSource::ReInitUnpackers()
{
    /* Initialize all readers */
    for (int i = 0; i < fReaders->GetEntriesFast(); ++i)
    {
        if (!((c4Reader*)fReaders->At(i))->ReInit())
        {
            c4LOG(fatal, "ReInit of a reader failed.");
            return kFALSE;
        }
    }

    return kTRUE;
}

Int_t UcesbSource::ReadIntFromString(const std::string& wholestr, const std::string& pattern)
{
    std::string tempstr = wholestr;
    tempstr.replace(0, tempstr.find(pattern) + pattern.length(), "");
    tempstr.replace(0, tempstr.find('=') + 1, "");
    return atoi(tempstr.c_str());
}

Int_t UcesbSource::ReadEvent(UInt_t i)
{
    const void* raw;
    ssize_t raw_words;
    int ret;
    (void)i; /* Why is i not used? Outer loop seems not to use it. */

    c4LOG(debug2, "ReadEvent " << fNEvent);

    fNEvent++;

    if (fNEvent > fEntryMax && fEntryMax != -1 && fInputFile.is_open())
    {

        c4LOG(info, "ReadEvent()");

        std::string buffer;
        do
        {
            getline(fInputFile, buffer);
            LOG(info) << "read from file: \"" << buffer << "\"";
            if (buffer.find("EVENT BEGIN") == 0)
            {
                fRunId = ReadIntFromString(buffer, "RUNID");
                fEventHeader->SetRunId(fRunId);
                
            }
            if (buffer.find("EVENT") == 0){
                continue;
            }
            Int_t fInit = atoi(buffer.c_str());
            buffer.erase(0, buffer.find(' ') + 1);
            fEntryMax = atoi(buffer.c_str());


        } while (fInputFile && buffer.compare("EVENT END"));
    }

    /* Need to initialize first */
    if (nullptr == fFd)
    {
        Init();
    }

    /* Fetch data */
    ret = fLiveStream ? WaitForEvent() : fClient.fetch_event(fEvent, fEventSize);
    if (kStopped == ret)
    {
        c4LOG(info, "Stopped while waiting for data.");
        return 1;
    }
    if (0 == ret)
    {
        LOG(info) << "End of input";
        fEndOfInput = kTRUE;
        return 1;
    }
    if (-1 == ret)
    {
        /* No more events can be read.  End the run as at the end of the
         * input, so that everything processed so far is saved.
         */
        c4LOG(error, "Lost the data from the unpacker (" << fClient.last_error() << "). "
              "THE DATA MAY BE INCOMPLETE. Ending the run and saving the "
              << fNEvent - 1 << " events received so far.");
        fEndOfInput = kTRUE;
        return 1;
    }

    /* Get raw data, if any */
    ret = fClient.get_raw_data(&raw, &raw_words);
    if (0 != ret)
    {
        perror("ext_data_clnt::get_raw_data()");
        c4LOG(fatal, "Failed to get raw data.");
        return 0;
    }

    /* Run detector specific readers */
    for (int r = 0; r < fReaders->GetEntriesFast(); ++r)
    {   
        c4Reader* reader = (c4Reader*)fReaders->At(r);

        LOG(debug2) << "  Reading reader " << r << " (" << reader->GetName() << ")";
        reader->Read();
    }

    /* Display raw data */
    if (raw) // default "raw"
    {
        int w, j;
        const uint32_t* u = (const uint32_t*)raw;

        LOG(info) << "  Raw data:";
        for (w = 0; w < raw_words; w += 8)
        {
            printf("    RAW%4x:", w);
            for (j = 0; j < 8 && w + j < raw_words; j++)
                printf(" %08x", u[w + j]);
            printf("\n");
        }
    }

    return 0;
}

/* When the unpacker or the time stitcher dies, the data also just ends, exactly
 * like at the normal end of the input. Only the exit status tells the difference.
 */
void UcesbSource::CheckExitStatus(const char* program, int status)
{
    int sig = 0;
    if (WIFSIGNALED(status))
        sig = WTERMSIG(status);
    else if (WEXITSTATUS(status) > 128)
        sig = WEXITSTATUS(status) - 128; /* Killed, as reported by the shell. */

    /* Ctrl+C also stops the programs, that is no surprise to the user. */
    if (status == 0 || sig == SIGINT)
        return;

    std::ostringstream reason;
    if (sig)
        reason << "stopped unexpectedly (" << strsignal(sig) << ")";
    else
        reason << "stopped with an error (exit code " << WEXITSTATUS(status) << ")";

    /* ucesb returns 2 for all of these, also when the server closes the stream normally. */
    if (fLiveStream && !sig && WEXITSTATUS(status) == 2)
    {
        c4LOG(warn, "The data stream has ended: the server closed it, the connection was lost, or there were "
              "too many bad events. The " << program << " messages above say which. "
              "Start c4Root again to go on with the stream.");
        return;
    }

    c4LOG(warn, "The " << program << " " << reason.str() << ". THE DATA MAY BE INCOMPLETE: "
          "events may be missing from the end. See the " << program << " messages above.");
}

void UcesbSource::CheckTimeStitcherStatus()
{
    std::string text;
    char buf[64];
    ssize_t n;
    while ((n = read(fStatusFd, buf, sizeof(buf))) > 0)
        text.append(buf, n);

    /* If the unpacker stopped first (e.g. at the event limit), then the
     * stitcher had nowhere to send its data, and any error is due to that.
     */
    std::istringstream reports(text);
    std::string program;
    int code = 0;
    if (reports >> program >> code && program == "stitcher")
        CheckExitStatus("time stitcher", W_EXITCODE(code, 0));
}

void UcesbSource::Close()
{
    // Shuffled to remove the double-call crash - NH
    //
    /* Close pipe */
    if (nullptr != fFd)
    {
        int ret;

        /* Close client connection */
        ret = fClient.close();
        // CEJ
        // this returns 0 (correct for closing)
        // then it tries again and receives -1, and thus "fails"
        // second attempt occurs upon gApplication->Terminate();
        // not sure whats going on.

        if (0 != ret)
        {
            c4LOG(fatal, "ext_data_clnt::close() failed ret = " << ret);
        }
        int status;
        Bool_t stopped = kTRUE;
        if (fLiveStream)
        {
            fclose(fFd);
            stopped = StopUnpacker(status);
        }
        else
        {
            status = pclose(fFd);
            if (-1 == status)
            {
                // perror("pclose()");
                c4LOG(fatal, "pclose() failed");
                abort();
            }
        }
        fFd = nullptr;
        if (fEndOfInput && stopped)
        {
            if (fStatusFd != -1)
                CheckTimeStitcherStatus();
            CheckExitStatus("unpacker", status);
        }
        fEndOfInput = kFALSE;
        if (fStatusFd != -1)
            close(fStatusFd);
        fStatusFd = -1;
    }

    if (fInputFile.is_open())
        fInputFile.close();
}

void UcesbSource::Reset()
{
    for (int i = 0; i < fReaders->GetEntriesFast(); ++i)
    {
        ((c4Reader*)fReaders->At(i))->Reset();
    }
}

Bool_t UcesbSource::SpecifyRunId()
{
    if (ReadEvent(0) == 0)
        return true;
    return false;
}

//_____________________________________________________________________________

void UcesbSource::FillEventHeader(EventHeader* feh) { 
    ((EventHeader*)feh)->SetRunId(fRunId);
    }

ClassImp(UcesbSource);
