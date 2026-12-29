// For 60 pictures a second. The game draws 30, and the port puts one between each two: the commands of the new picture once more, with every place halfway
// between the last picture and this one. The drawing code of the game knows best what belongs together, so it tells here what it draws. Nothing of the game
// changes by it, and without BETWEEN_ON the calls are not made. The console does not have them.
#ifndef PORT_BETWEEN_H
#define PORT_BETWEEN_H
#if __GNUC__ >= 3
extern "C" {
extern int gBetweenOn;          // the picture that is drawn now gets one before it

// Matrices are those of the game: 16 floats, row vectors.
// A camera from here on. `key` is the same in each picture. isCamera: the eye of a player; when it jumps, there is nothing in between.
void Between__BeginView(const void* key, const float* worldToView, int isCamera);
void Between__EndView();
// Before BeginView: the player himself has turned the camera by so many degrees since the last picture, about a point so far in front of it. That is no jump.
void Between__Turned(float degrees, float distance);

// The next model matrix that is loaded belongs to this thing, whose matrix to the world this is. Without the call the thing stands still in the world.
void Between__Place(const void* thing, const float* toWorld);
void Between__PlaceOnScreen();                  // the next one has nothing to do with the camera
void Between__ModelLoaded(const float* toView); // it is loaded now, with the matrix for normals behind it

// The bones of the thing that was placed last: matrices from its rest pose to the present one, `stride` bytes apart, and where in the rest pose the joint of
// each is, about which it turns. `environment` as in Model__DrawBatches, or 0.
void Between__Bones(const float* bones, int stride, int count, const float* joints, int jointStride, const float* environment);
// Behind a SET_ARRAY: the array for the picture in between is another one, if there is one.
enum { kBetween_BonePositions, kBetween_BoneNormals, kBetween_BoneEnvironment, kBetween_Vertices, kBetween_ArrayKinds };
void Between__ArraySet(int kind);

// The vertices of a buffer that the game changes itself, before the SET_ARRAY. `data` is another block after each change.
void Between__Vertices(const void* buffer, const void* data, int count, int stride);
// A quad of a stream has been written to `corners`, four positions. Only its middle moves.
void Between__Quad(const void* key, const float* corners);
// Before the SET_ARRAY: the positions of a stream that are drawn next, with the quads in it.
void Between__Stream(const float* positions, int count);

// An item of a menu lies on another one, or with parent 0 on the screen, which is width x height. `pivot` and `size` are in its own space, with the parent's matrix it
// goes to the screen. A window goes halfway with all that is on it, and what lies on it goes its own way there: halfway, or, after a jump, not at all.
void Between__Item(const void* item, const void* parent, const float* toParent, const float* parentToScreen, const float* pivot, const float* size, float width, float height);
void Between__ItemReads(const void* item, const char* text);     // with another text its letters are others, and have not moved from the places of the last ones
void Between__ItemGone(const void* item);
// The quads that are drawn on the screen, 1 by 1: first all of them, by their ids, each with its item or 0. A shadow keeps
// its distance `shadow` from the item, however large that is. HalfwayOnScreen returns 0 for a quad that stands still.
void Between__OnScreen(int id, const void* item, const float* shadow, const float* corners);
int Between__HalfwayOnScreen(int id, float* corners);
void Between__ScreenQuad(int id, const float* corners, const float* halfway);   // written to a stream like that, `halfway` or 0

// The texture matrix that is loaded now belongs to this layer of this thing.
void Between__TextureLoaded(const void* thing, int layer, const float* matrix);
// The texture of the camera `key` (one of BeginView in this picture, or 0) is laid over things from here on; the matrix takes the world to the texture.
void Between__BeginProjector(const void* key, const float* worldToTexture);
void Between__ProjectorLoaded(const void* thing, const float* toWorld);    // the texture matrix for this thing is loaded now

void Between__LightLoaded(int turnsOnly);       // a light is loaded now; turnsOnly: the game gave it the turn of the camera but not its place
void Between__BeginSkip();                      // what comes until EndSkip is for the game's own picture only
void Between__EndSkip();
}
#define BETWEEN(call) do { if (gBetweenOn) Between__##call; } while (0)
#else
#define BETWEEN(call) ((void)0)
#endif
#endif
